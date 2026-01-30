#include <folly/init/Init.h>
#include <folly/executors/IOThreadPoolExecutor.h>
#include <iostream>
#include <fstream>
#include <unistd.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sched.h>
#include <sys/sysinfo.h>
#include "velox/common/base/Fs.h"
#include "velox/common/file/FileSystems.h"
#include "velox/common/memory/Memory.h"
#include "velox/connectors/hive/HiveConnector.h"
#include "velox/connectors/hive/HiveConnectorSplit.h"
#include "velox/dwio/parquet/RegisterParquetReader.h"
#include "velox/functions/prestosql/aggregates/RegisterAggregateFunctions.h"
#include "velox/functions/prestosql/registration/RegistrationFunctions.h"
#include "velox/parse/Expressions.h"
#include "velox/parse/ExpressionsParser.h"
#include "velox/parse/TypeResolver.h"
#include "velox/exec/Task.h"
#include "velox/exec/tests/utils/PlanBuilder.h"
#include "velox/exec/tests/utils/AssertQueryBuilder.h"
#include "velox/exec/Split.h"
#include "velox/exec/PlanNodeStats.h"
#include "velox/vector/BaseVector.h"
#include "velox/type/Type.h"
#include "velox/exec/Cursor.h"
#include "tpchQueryLibrary.h"
#include "tpchTableSchema.h"
#include "imdbTableSchema.h"
#include "joinOrderLibrary.h"
#include "planSerialization2.h"

#define QUERY_N 5
#define IO_THREADS_N 16
#define PARQUET_PREFETCH_ROWS 1
#define MAX_COALESCED_BYTES (128 << 20)
#define MAX_COALESCED_DISTANCE_BYTES "512kB"
#define NUM_DRIVERS 16
#define SPLIT_PRELOAD_PER_DRIVER 2
#define NUM_SPLITS_PER_FILE 10

using namespace facebook::velox;
using namespace facebook::velox::core;
using namespace facebook::velox::exec;
using namespace facebook::velox::exec::test;

static std::string databaseDir;


const std::string pathFor(TpchTable t)
{
    return fmt::format("{}/{}.parquet", databaseDir, getTpchTableNames(t));
}

const std::string pathFor(IMDbTable t)
{
    return fmt::format("{}/{}.parquet", databaseDir, getIMDbTableNames(t));
}


bool limit_cpu(int n_cores) {
    cpu_set_t     set;
    CPU_ZERO(&set);

    long cpu_max_n = sysconf(_SC_NPROCESSORS_ONLN);

    if (n_cores > cpu_max_n) {
        std::cerr << "Error: too many cores selected\n";
        return false;
    }

    for (int i=0; i<n_cores; i++) {
        CPU_SET(i, &set);
    }

    if(sched_setaffinity(0, sizeof(set), &set)) {
        std::cerr << "Error: Failure in setting affinity\n";
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        std::cout << "Usage ./query <queries type 0<TPCH> 1<JOB>> <path to dataset dir> <output file name>\n e.g. ./query 0 /data/tpch_0.5 dataset_0.5.csv\n";
    }

    // Load queries tpch or imdb
    const auto& queries = [argv]() -> const auto& {
        if (std::string(argv[1]) == "0") {
            return QUERIES;
        }
        return JOB_QUERIES;
    }();

    databaseDir = argv[2];

    // Fetch total ram
    std::ifstream in("/sys/fs/cgroup/memory.max");
    uint64_t total_ram;
    in >> total_ram;
    in.close();

    // Initialize executor
    folly::Init init{&argc, &argv, false};

    // Initializes the memory manager and filesystem
    memory::MemoryManager::Options options;
    options.useMmapAllocator = true;
    options.allocatorCapacity = (int64_t) 6400000000;
    options.useMmapArena = true;          
    options.mmapArenaCapacityRatio = 1;
    memory::initializeMemoryManager(options);
    
    // Register Presto aggregate functions.
    functions::prestosql::registerAllScalarFunctions();
    aggregate::prestosql::registerAllAggregateFunctions();
    parse::registerTypeResolver();
    filesystems::registerLocalFileSystem();

    // Initialize Hive connector
    auto ioExecutor = std::make_unique<folly::IOThreadPoolExecutor>(IO_THREADS_N);

    auto configurationValues = std::unordered_map<std::string, std::string>();
    configurationValues[connector::hive::HiveConfig::kMaxCoalescedBytes] =
        std::to_string(MAX_COALESCED_BYTES);
    configurationValues[connector::hive::HiveConfig::kMaxCoalescedDistance] =
        MAX_COALESCED_DISTANCE_BYTES;
    configurationValues[connector::hive::HiveConfig::kPrefetchRowGroups] =
        std::to_string(PARQUET_PREFETCH_ROWS);
    auto properties = std::make_shared<const config::ConfigBase>(
        std::move(configurationValues));

    const std::string kHiveConnectorId = "test-hive";
    connector::hive::HiveConnectorFactory factory;
    auto hiveConnector = factory.newConnector(
        kHiveConnectorId, properties, ioExecutor.get());
    connector::registerConnector(hiveConnector);
    parquet::registerParquetReaderFactory();


    std::ofstream out(argv[3]);
    out
        << "cpu_n" 
        << "\ttotal_ram"
        << "\tavail_ram"
        << serializePlanHeader2()
        << "\twhole_query_output_rows" 
        << "\n";

    for (int cpu_n=1; cpu_n <= sysconf(_SC_NPROCESSORS_ONLN); cpu_n++) {
        // Limiting cpu cores
        limit_cpu(cpu_n);
        
        std::vector<JoinablePlanBuilder::JoinAlgorithm> joinTypes{JoinablePlanBuilder::JoinAlgorithm::Hash, JoinablePlanBuilder::JoinAlgorithm::Merge};

        for (auto joinType : joinTypes) {
            
            for (const auto& query : queries)
            {
                auto q = query(false, joinType);

                // Create executor
                CursorParameters params;
                params.maxDrivers = NUM_DRIVERS;
                params.planNode = q.plan;
                params.queryConfigs[core::QueryConfig::kMaxSplitPreloadPerDriver] =
                    std::to_string(SPLIT_PRELOAD_PER_DRIVER);
                
                for (auto i=0; i < QUERY_N; i++) {
                    // Fetch current ram
                    in = std::ifstream("/sys/fs/cgroup/memory.current");
                    uint64_t current_ram;
                    in >> current_ram;
                    in.close();
                    uint64_t avail_ram = total_ram - current_ram;

                    auto addSplits = [&](TaskCursor* taskCursor) {
                        auto& task = taskCursor->task();
                        if (!taskCursor->noMoreSplits()) {
                            for (auto &scan : q.scans) {
                                std::string tablePath;
                                // Handle variant type for table enum
                                std::visit([&](auto&& table) {
                                    tablePath = pathFor(table);
                                }, scan.second);
                                
                                auto split = std::make_shared<connector::hive::HiveConnectorSplit>(
                                    kHiveConnectorId, tablePath, dwio::common::FileFormat::PARQUET);
                                task->addSplit(scan.first, Split{split});
                                task->noMoreSplits(scan.first);
                            }
                        }
                        taskCursor->setNoMoreSplits();
                    };
                    
                    auto result = readCursor(params, addSplits);
                    exec::test::waitForTaskCompletion(result.first->task().get());
                    
                    uint64_t totalOutputRows = 0;
                    for (const auto& vector : result.second) {
                        totalOutputRows += vector->size();
                    }

                    auto planInfo = serializePlan2(q.plan, result.first->task().get()->taskStats());
                    for (const auto& row : planInfo) {
                        out
                            << cpu_n 
                            << "\t" << total_ram
                            << "\t" << avail_ram
                            << row
                            << "\t" << totalOutputRows
                            << "\n";
                    }
                    out.flush();
                }
            }
        }

    }

    out.close();
    return 0;
}
