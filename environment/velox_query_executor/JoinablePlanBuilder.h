#pragma once

#include "velox/exec/tests/utils/PlanBuilder.h"
#include "tpchTableSchema.h"
#include "imdbTableSchema.h"
#include <iostream>
#include <variant>
#include <vector>


using namespace facebook::velox;
using namespace facebook::velox::core;
using namespace facebook::velox::exec;
using namespace facebook::velox::exec::test;

struct PlanExt
{
    PlanNodePtr plan;
    // Supports both TPC-H and IMDB tables using std::variant
    std::vector<std::pair<PlanNodeId, std::variant<enum TpchTable, enum IMDbTable>>> scans;
};

struct JoinableNode {
    core::PlanNodePtr node;
    bool isSorted = false;
    std::vector<std::string> sortedKeys;

    JoinableNode() = default;
    explicit JoinableNode(core::PlanNodePtr n) : node(std::move(n)) {}
};

class JoinablePlanBuilder
{
public:
    JoinablePlanBuilder(std::shared_ptr<PlanNodeIdGenerator> idGen)
        : idGen_(idGen), builder_(idGen) { clearSorted(); }

    JoinablePlanBuilder(std::shared_ptr<PlanNodeIdGenerator> idGen, const core::PlanNodePtr& seed)
        : idGen_(idGen), builder_(seed, idGen) { clearSorted(); }
    
    // Our custom joins
    enum class JoinAlgorithm { Hash, Merge, NestedLoop };

    JoinablePlanBuilder& joinSelector(
        JoinAlgorithm algorithm,
        const std::vector<std::string>& leftKeys,
        const std::vector<std::string>& rightKeys,
        // const core::PlanNodePtr& build,
        const JoinableNode& build,
        const std::string& filter,
        const std::vector<std::string>& outputLayout,
        core::JoinType joinType = core::JoinType::kInner,
        bool nullAware = false
    );

    // still implementing (don't use it!!)
    JoinablePlanBuilder& smartJoin();

    // Table Scan overloads
    JoinablePlanBuilder& tableScan(
        const RowTypePtr& outputType,
        const std::vector<std::string>& subfieldFilters = {},
        const std::string& remainingFilter = "",
        const RowTypePtr& dataColumns = nullptr,
        const connector::ColumnHandleMap& assignments = {});

    JoinablePlanBuilder& tableScan(
        const std::string& tableName,
        const RowTypePtr& outputType,
        const std::unordered_map<std::string, std::string>& columnAliases = {},
        const std::vector<std::string>& subfieldFilters = {},
        const std::string& remainingFilter = "",
        const RowTypePtr& dataColumns = nullptr,
        const connector::ColumnHandleMap& assignments = {});
    

    // filtersAsNode inline defined
    JoinablePlanBuilder& filtersAsNode(bool filtersAsNode) {
        builder_.filtersAsNode(filtersAsNode);
        return *this;
    }


    // captureScanNodeId inline defined
    JoinablePlanBuilder& captureScanNodeId(core::PlanNodeId& id) {
        builder_.captureScanNodeId(id);
        return *this;
    }


    // planNode forwarder
    JoinableNode planNode();


    // filter forward er
    JoinablePlanBuilder& filter(const std::string& filter);

    // project forwarder
    JoinablePlanBuilder& project(const std::vector<std::string>& projections);


    // hashJoin forwarder
    JoinablePlanBuilder& hashJoin(
        const std::vector<std::string>& leftKeys,
        const std::vector<std::string>& rightKeys,
        const core::PlanNodePtr& build,
        const std::string& filter,
        const std::vector<std::string>& outputLayout,
        core::JoinType joinType = core::JoinType::kInner,
        bool nullAware = false);


    // nestedLoopJoin overloads
    JoinablePlanBuilder& nestedLoopJoin(
    //   const core::PlanNodePtr& right,
        const JoinableNode& right,
        const std::string& joinCondition,
        const std::vector<std::string>& outputLayout,
        core::JoinType joinType = core::JoinType::kInner);

    JoinablePlanBuilder& nestedLoopJoin(
        // const core::PlanNodePtr& right,
        const JoinableNode& right,
        const std::vector<std::string>& outputLayout,
        core::JoinType joinType = core::JoinType::kInner);

    
    // Merge Join overloads
    // this one is the deafult provided by the velox library
    JoinablePlanBuilder& mergeJoin(
        const std::vector<std::string>& leftKeys,
        const std::vector<std::string>& rightKeys,
        // const core::PlanNodePtr& build,
        const JoinableNode& build,
        const std::string& filter,
        const std::vector<std::string>& outputLayout,
        core::JoinType joinType = core::JoinType::kInner);

    
    // Partial Aggregation forwarder
    JoinablePlanBuilder& partialAggregation(
        const std::vector<std::string>& groupingKeys,
        const std::vector<std::string>& aggregates,
        const std::vector<std::string>& masks = {})
    {
        builder_.partialAggregation(groupingKeys, aggregates, masks);
        clearSorted();
        return *this;
    }


    // Final Aggregation overloads
    JoinablePlanBuilder& finalAggregation(
        const std::vector<std::string>& groupingKeys,
        const std::vector<std::string>& aggregates,
        const std::vector<std::vector<TypePtr>>& rawInputTypes)
    {
        builder_.finalAggregation(groupingKeys, aggregates, rawInputTypes);
        clearSorted();
        return *this;
    }

    JoinablePlanBuilder& finalAggregation();


    // Single Aggregation forwarder
    JoinablePlanBuilder& singleAggregation(
        const std::vector<std::string>& groupingKeys,
        const std::vector<std::string>& aggregates,
        const std::vector<std::string>& masks = {})
    {
        builder_.singleAggregation(groupingKeys, aggregates, masks);
        clearSorted();
        return *this;
    }


    // Local Partition overloads
    // This one is an unnecessary overload, keeping it for archive
    // JoinablePlanBuilder& localPartition(
    //     const std::vector<std::string>& keys,
    //     const std::vector<core::PlanNodePtr>& sources);

    JoinablePlanBuilder& localPartition(const std::vector<std::string>& keys);

    JoinablePlanBuilder& localPartition(
        int numBuckets,
        const std::vector<column_index_t>& channels,
        const std::vector<VectorPtr>& constValues);

    
    // Order By forwarder
    JoinablePlanBuilder& orderBy(const std::vector<std::string>& keys, bool isPartial);


    // Limit forwarder
    JoinablePlanBuilder& limit(int64_t offset, int64_t count, bool isPartial);

 
private:
    bool isSorted_ = false;
    std::vector<std::string> sortedKeys_;
    std::shared_ptr<PlanNodeIdGenerator> idGen_;

    PlanBuilder builder_;

    void markSorted(const std::vector<std::string>& keys);
    void clearSorted();
    bool isPrefix(const std::vector<std::string>& full, const std::vector<std::string>& prefix) const;
};