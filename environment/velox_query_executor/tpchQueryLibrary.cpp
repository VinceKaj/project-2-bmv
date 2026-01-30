#include "tpchQueryLibrary.h"

PlanExt getMyQ2(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;
    std::vector<std::string> supplierColumnsSubQuery = {
        "s_suppkey", "s_nationkey"};
    std::vector<std::string> nationColumnsSubQuery = {
        "n_nationkey", "n_regionkey"};
    std::vector<std::string> supplierColumns = {
        "s_acctbal",
        "s_name",
        "s_address",
        "s_phone",
        "s_comment",
        "s_suppkey",
        "s_nationkey"};
    std::vector<std::string> partColumns = {
        "p_partkey", "p_mfgr", "p_size", "p_type"};
    std::vector<std::string> partsuppColumns = {
        "ps_partkey", "ps_suppkey", "ps_supplycost"};
    std::vector<std::string> nationColumns = {
        "n_nationkey", "n_name", "n_regionkey"};
    std::vector<std::string> regionColumns = {"r_regionkey", "r_name"};

    auto supplierSelectedRowTypeSubQuery = getSupplierType(supplierColumnsSubQuery);
    auto nationSelectedRowTypeSubQuery = getNationType(nationColumnsSubQuery);
    auto partSelectedRowType = getPartType(partColumns);
    auto supplierSelectedRowType = getSupplierType(supplierColumns);
    auto partsuppSelectedRowType = getPartSuppType(partsuppColumns);
    auto nationSelectedRowType = getNationType(nationColumns);
    auto regionSelectedRowType = getRegionType(regionColumns);

    const std::string regionNameFilter = "r_name = 'EUROPE'";

    auto planNodeIdGenerator = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId supplierScanIdSubQuery;
    PlanNodeId partsuppScanIdSubQuery;
    PlanNodeId nationScanIdSubQuery;
    PlanNodeId regionScanIdSubQuery;
    PlanNodeId partScanId;
    PlanNodeId supplierScanId;
    PlanNodeId partsuppScanId;
    PlanNodeId nationScanId;
    PlanNodeId regionScanId;

    auto regionSubQuery = JoinablePlanBuilder(planNodeIdGenerator)
                              .filtersAsNode(filtersAsNode)
                              .tableScan(regionSelectedRowType)
                              .filter(regionNameFilter)
                              .captureScanNodeId(regionScanIdSubQuery)
                              .planNode();
    planExt.scans.emplace_back(regionScanIdSubQuery, TpchTable::Region);

    auto nationJoinRegionSubQuery =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(
                nationSelectedRowTypeSubQuery)
            .captureScanNodeId(nationScanIdSubQuery)
            .joinSelector(
                algorithm,
                {"n_regionkey"},
                {"r_regionkey"},
                regionSubQuery,
                "",
                {"n_nationkey"})
            .planNode();
    planExt.scans.emplace_back(nationScanIdSubQuery, TpchTable::Nation);

    auto supplierJoinNationJoinRegionSubQuery =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(
                supplierSelectedRowTypeSubQuery)
            .captureScanNodeId(supplierScanIdSubQuery)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nationJoinRegionSubQuery,
                "",
                {"s_suppkey"})
            .planNode();
    planExt.scans.emplace_back(supplierScanIdSubQuery, TpchTable::Supplier);

    auto part = JoinablePlanBuilder(planNodeIdGenerator)
                    .filtersAsNode(filtersAsNode)
                    .tableScan(partSelectedRowType)
                    .filter("p_type like '%BRASS'")
                    .captureScanNodeId(partScanId)
                    .filter("p_size = 15")
                    .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    auto region = JoinablePlanBuilder(planNodeIdGenerator)
                      .filtersAsNode(filtersAsNode)
                      .tableScan(regionSelectedRowType)
                      .filter(regionNameFilter)
                      .captureScanNodeId(regionScanId)
                      .planNode();
    planExt.scans.emplace_back(regionScanId, TpchTable::Region);

    auto nationJoinRegion =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationSelectedRowType)
            .captureScanNodeId(nationScanId)
            .joinSelector(
                algorithm,
                {"n_regionkey"},
                {"r_regionkey"},
                region,
                "",
                {"n_nationkey", "n_name"})
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    auto supplierJoinNationJoinRegion =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierSelectedRowType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nationJoinRegion,
                "",
                mergeColumnNames(supplierColumns, {"n_name"}))
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    auto partsuppJoinPartJoinSupplierJoinNationJoinRegion =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppSelectedRowType)
            .captureScanNodeId(partsuppScanId)
            .joinSelector(
                algorithm,
                {"ps_partkey"},
                {"p_partkey"},
                part,
                "",
                {"ps_suppkey", "ps_supplycost", "p_partkey", "p_mfgr"})
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplierJoinNationJoinRegion,
                "",
                mergeColumnNames(
                    supplierColumns,
                    {"ps_supplycost", "p_partkey", "p_mfgr", "n_name"}))
            .planNode();
    planExt.scans.emplace_back(partsuppScanId, TpchTable::PartSupp);

    auto plan =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppSelectedRowType)
            .captureScanNodeId(partsuppScanIdSubQuery)
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplierJoinNationJoinRegionSubQuery,
                "",
                {"ps_supplycost", "ps_partkey"})
            .partialAggregation(
                {"ps_partkey"}, {"min(ps_supplycost) AS min_supplycost"})
            .localPartition({"ps_partkey"})
            .finalAggregation() // TODO: Bhuvan it's not working :(
            .joinSelector(
                algorithm,
                {"ps_partkey"},
                {"p_partkey"},
                partsuppJoinPartJoinSupplierJoinNationJoinRegion,
                "ps_supplycost = min_supplycost",
                mergeColumnNames(
                    supplierColumns, {"p_partkey", "p_mfgr", "n_name"}))
            .orderBy({"s_acctbal DESC", "n_name", "s_name", "p_partkey"}, false)
            .project(
                {"s_acctbal",
                 "s_name",
                 "n_name",
                 "p_partkey",
                 "p_mfgr",
                 "s_address",
                 "s_phone",
                 "s_comment"})
            .limit(0, 100, false)
            .planNode();
    planExt.scans.emplace_back(partsuppScanIdSubQuery, TpchTable::PartSupp);
    planExt.plan = plan.node;
    
    return planExt;
}

PlanExt getMyQ3(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q3
    std::vector<std::string> lineitemColumns = {
        "l_shipdate",
        "l_orderkey",
        "l_extendedprice",
        "l_discount"};

    std::vector<std::string> ordersColumns = {
        "o_orderdate",
        "o_shippriority",
        "o_custkey",
        "o_orderkey"};

    std::vector<std::string> customerColumns = {
        "c_custkey",
        "c_mktsegment"};

    // RowTypes from our schema helpers (analogous to getRowType in the original benchmark)
    auto lineitemSelectedRowType = getLineItemType(lineitemColumns);
    auto ordersSelectedRowType   = getOrdersType(ordersColumns);
    auto customerSelectedRowType = getCustomerType(customerColumns);

    // Filters – equivalent logic to Q3:
    //   c_mktsegment = 'BUILDING'
    //   o_orderdate < DATE '1995-03-15'
    //   l_shipdate  > DATE '1995-03-15'
    const std::string customerFilter   = "c_mktsegment = 'BUILDING'";
    const std::string orderDateFilter  = "o_orderdate < DATE '1995-03-15'";
    const std::string shipDateFilter   = "l_shipdate > DATE '1995-03-15'";

    auto planNodeIdGenerator = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId ordersScanId;
    PlanNodeId customerScanId;

    // Customers scan + filter
    auto customers =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerSelectedRowType)
            .filter(customerFilter)
            .captureScanNodeId(customerScanId)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Orders scan + filter + join on custkey
    auto custkeyJoinNode =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersSelectedRowType)
            .filter(orderDateFilter)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_custkey"},
                {"c_custkey"},
                customers,
                "",
                {"o_orderdate", "o_shippriority", "o_orderkey"})
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Lineitem scan + filter, then revenue projection, join, aggregation, order, limit
    auto plan =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemSelectedRowType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanId)
            .project({
                "CAST(l_extendedprice AS double) * (1.0 - CAST(l_discount AS double)) AS part_revenue",
                "l_orderkey"
            })
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                custkeyJoinNode,
                "",
                {"l_orderkey", "o_orderdate", "o_shippriority", "part_revenue"})
            .partialAggregation(
                {"l_orderkey", "o_orderdate", "o_shippriority"},
                {"sum(part_revenue) as revenue"})
            .localPartition(std::vector<std::string>{})
            .finalAggregation()
            .project({"l_orderkey", "revenue", "o_orderdate", "o_shippriority"})
            .orderBy({"revenue DESC", "o_orderdate"}, false)
            .limit(0, 10, false)
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ4(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q4
    std::vector<std::string> ordersColumns = {
        "o_orderdate",
        "o_orderpriority",
        "o_orderkey"};

    std::vector<std::string> lineitemColumns = {
        "l_orderkey",
        "l_commitdate",
        "l_receiptdate"};

    // RowTypes from our schema helpers
    auto ordersSelectedRowType   = getOrdersType(ordersColumns);
    auto lineitemSelectedRowType = getLineItemType(lineitemColumns);

    // Use formatDateFilter exactly like the original TpchQueryBuilder::getQ4Plan
    std::string orderDateFilter = formatDateFilter(
        "o_orderdate",
        ordersSelectedRowType,
        "'1993-07-01'",
        "'1993-09-30'");

    auto planNodeIdGenerator = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId ordersScanId;

    // Orders scan + date filter
    auto orders =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersSelectedRowType)
            .filter(orderDateFilter)
            .captureScanNodeId(ordersScanId)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Lineitem scan + commit<receipt filter, distinct orderkeys,
    // right-semi join with orders, then aggregate by priority
    auto plan =
        JoinablePlanBuilder(planNodeIdGenerator)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemSelectedRowType)
            .filter("l_commitdate < l_receiptdate")
            .captureScanNodeId(lineitemScanId)
            .partialAggregation({"l_orderkey"}, {})
            .localPartition({"l_orderkey"})
            .finalAggregation()
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                orders,
                "",
                {"o_orderpriority"},
                ::facebook::velox::core::JoinType::kRightSemiFilter)
            .partialAggregation({"o_orderpriority"}, {"count(0) AS order_count"})
            .finalAggregation()
            .orderBy({"o_orderpriority"}, false)
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ5(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q5
    std::vector<std::string> customerColumns = {"c_custkey", "c_nationkey"};
    std::vector<std::string> ordersColumns = {
        "o_orderdate", "o_custkey", "o_orderkey"};
    std::vector<std::string> lineitemColumns = {
        "l_suppkey", "l_orderkey", "l_discount", "l_extendedprice"};
    std::vector<std::string> supplierColumns = {"s_nationkey", "s_suppkey"};
    std::vector<std::string> nationColumns = {
        "n_nationkey", "n_name", "n_regionkey"};
    std::vector<std::string> regionColumns = {"r_regionkey", "r_name"};

    // RowTypes from tpchTableSchema
    auto customerType = getCustomerType(customerColumns);
    auto ordersType = getOrdersType(ordersColumns);
    auto lineitemType = getLineItemType(lineitemColumns);
    auto supplierType = getSupplierType(supplierColumns);
    auto nationType = getNationType(nationColumns);
    auto regionType = getRegionType(regionColumns);

    // Filters
    const std::string regionNameFilter = "r_name = 'ASIA'";
    std::string orderDateFilter = formatDateFilter(
        "o_orderdate",
        ordersType,
        "'1994-01-01'",
        "'1994-12-31'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId customerScanId;
    PlanNodeId ordersScanId;
    PlanNodeId lineitemScanId;
    PlanNodeId supplierScanId;
    PlanNodeId nationScanId;
    PlanNodeId regionScanId;

    // Region filter
    auto region =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(regionType)
            .filter(regionNameFilter)
            .captureScanNodeId(regionScanId)
            .planNode();
    planExt.scans.emplace_back(regionScanId, TpchTable::Region);

    // Orders filtered by date
    auto orders =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .filter(orderDateFilter)
            .captureScanNodeId(ordersScanId)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Customer scan
    auto customer =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Nation ⋈ Region
    auto nationJoinRegion =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .captureScanNodeId(nationScanId)
            .joinSelector(
                algorithm,
                {"n_regionkey"},
                {"r_regionkey"},
                region,
                "",
                {"n_nationkey", "n_name"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // Supplier ⋈ (Nation ⋈ Region)
    auto supplierJoin =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nationJoinRegion,
                "",
                {"s_suppkey", "n_name", "s_nationkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Final plan
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemScanId)
            .project({
                "CAST(l_extendedprice AS double) * (1.0 - CAST(l_discount AS double)) AS part_revenue",
                "l_orderkey",
                "l_suppkey"})
            .joinSelector(
                algorithm,
                {"l_suppkey"},
                {"s_suppkey"},
                supplierJoin,
                "",
                {"n_name", "part_revenue", "s_nationkey", "l_orderkey"},
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                orders,
                "",
                {"n_name", "part_revenue", "s_nationkey", "o_custkey"},
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"s_nationkey", "o_custkey"},
                {"c_nationkey", "c_custkey"},
                customer,
                "",
                {"n_name", "part_revenue"},
                core::JoinType::kInner)
            .partialAggregation({"n_name"}, {"sum(part_revenue) as revenue"})
            .localPartition({})
            .finalAggregation()
            .orderBy({"revenue DESC"}, false)
            .project({"n_name", "revenue"})
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

// Q7: Replace IN(...) with an equivalent OR chain to avoid "complex literal" parsing
PlanExt getMyQ7(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q7
    std::vector<std::string> supplierColumns = {"s_nationkey", "s_suppkey"};
    std::vector<std::string> lineitemColumns = {
        "l_shipdate", "l_suppkey", "l_orderkey", "l_discount", "l_extendedprice"};
    std::vector<std::string> ordersColumns = {"o_custkey", "o_orderkey"};
    std::vector<std::string> customerColumns = {"c_custkey", "c_nationkey"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};

    // RowTypes from schema helpers
    auto supplierType  = getSupplierType(supplierColumns);
    auto lineitemType  = getLineItemType(lineitemColumns);
    auto ordersType    = getOrdersType(ordersColumns);
    auto customerType  = getCustomerType(customerColumns);
    auto nationType    = getNationType(nationColumns);

    // Replace IN(...) with an equivalent OR chain to avoid "complex literal" parsing
    const std::string nationFilter =
        "n_name = 'FRANCE' OR n_name = 'GERMANY'";

    std::string shipDateFilter = formatDateFilter(
        "l_shipdate",
        lineitemType,
        "'1995-01-01'",
        "'1996-12-31'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId supplierScanId;
    PlanNodeId lineitemScanId;
    PlanNodeId ordersScanId;
    PlanNodeId customerScanId;
    PlanNodeId suppNationScanId;
    PlanNodeId custNationScanId;

    // Customer-side nation filter
    auto custNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .filter(nationFilter)
            .captureScanNodeId(custNationScanId)
            .planNode();
    planExt.scans.emplace_back(custNationScanId, TpchTable::Nation);

    // Customer ⋈ Nation → cust_nation
    auto customerJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .joinSelector(
                algorithm,
                {"c_nationkey"},
                {"n_nationkey"},
                custNation,
                "",
                {"n_name", "c_custkey"},
                core::JoinType::kInner)
            .project({"n_name as cust_nation", "c_custkey"})
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Orders ⋈ (Customer⋈Nation)
    auto ordersJoinCustomer =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_custkey"},
                {"c_custkey"},
                customerJoinNation,
                "",
                {"cust_nation", "o_orderkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Supplier-side nation filter (separate scan)
    auto suppNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .filter(nationFilter)
            .captureScanNodeId(suppNationScanId)
            .planNode();
    planExt.scans.emplace_back(suppNationScanId, TpchTable::Nation);

    // Supplier ⋈ Nation → supp_nation
    auto supplierJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                suppNation,
                "",
                {"n_name", "s_suppkey"},
                core::JoinType::kInner)
            .project({"n_name as supp_nation", "s_suppkey"})
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Main plan:
    // Lineitem (ship date filtered) ⋈ Supplier/Nation ⋈ Orders/Customer/Nation,
    // then revenue aggregation by (supp_nation, cust_nation, year)
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanId)
            .joinSelector(
                algorithm,
                {"l_suppkey"},
                {"s_suppkey"},
                supplierJoinNation,
                "",
                {
                    "supp_nation",
                    "l_extendedprice",
                    "l_discount",
                    "l_shipdate",
                    "l_orderkey"
                },
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                ordersJoinCustomer,
                "(((cust_nation = 'FRANCE') AND (supp_nation = 'GERMANY')) OR "
                "((cust_nation = 'GERMANY') AND (supp_nation = 'FRANCE')))",
                {
                    "supp_nation",
                    "cust_nation",
                    "l_extendedprice",
                    "l_discount",
                    "l_shipdate"
                },
                core::JoinType::kInner)
            .project({
                "cust_nation",
                "supp_nation",
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as part_revenue",
                "year(l_shipdate) as l_year"})
            .partialAggregation(
                {"supp_nation", "cust_nation", "l_year"},
                {"sum(part_revenue) as revenue"})
            .localPartition({})
            .finalAggregation()
            .orderBy({"supp_nation", "cust_nation", "l_year"}, false)
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ8(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q8
    std::vector<std::string> partColumns = {"p_partkey", "p_type"};
    std::vector<std::string> supplierColumns = {"s_suppkey", "s_nationkey"};
    std::vector<std::string> lineitemColumns = {
        "l_suppkey", "l_orderkey", "l_partkey", "l_extendedprice", "l_discount"};
    std::vector<std::string> ordersColumns = {
        "o_orderdate", "o_orderkey", "o_custkey"};
    std::vector<std::string> customerColumns = {"c_nationkey", "c_custkey"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_regionkey"};
    std::vector<std::string> nationColumnsWithName = {
        "n_name", "n_nationkey", "n_regionkey"};
    std::vector<std::string> regionColumns = {"r_name", "r_regionkey"};

    // RowTypes from schema helpers
    auto partType              = getPartType(partColumns);
    auto supplierType          = getSupplierType(supplierColumns);
    auto lineitemType          = getLineItemType(lineitemColumns);
    auto ordersType            = getOrdersType(ordersColumns);
    auto customerType          = getCustomerType(customerColumns);
    auto nationType            = getNationType(nationColumns);
    auto nationTypeWithName    = getNationType(nationColumnsWithName);
    auto regionType            = getRegionType(regionColumns);

    // Order date filter (1995-01-01 to 1996-12-31)
    std::string orderDateFilter = formatDateFilter(
        "o_orderdate",
        ordersType,
        "'1995-01-01'",
        "'1996-12-31'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId partScanId;
    PlanNodeId supplierScanId;
    PlanNodeId lineitemScanId;
    PlanNodeId ordersScanId;
    PlanNodeId customerScanId;
    PlanNodeId nationScanId;
    PlanNodeId nationScanIdWithName;
    PlanNodeId regionScanId;

    // Nation with name (for supplier side)
    auto nationWithName =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationTypeWithName)
            .captureScanNodeId(nationScanIdWithName)
            .planNode();
    planExt.scans.emplace_back(nationScanIdWithName, TpchTable::Nation);

    // Region filtered to AMERICA
    auto region =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(regionType)
            .filter("r_name = 'AMERICA'")
            .captureScanNodeId(regionScanId)
            .planNode();
    planExt.scans.emplace_back(regionScanId, TpchTable::Region);

    // Part filtered to ECONOMY ANODIZED STEEL
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter("p_type = 'ECONOMY ANODIZED STEEL'")
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // Nation ⋈ Region (no name here, just keys)
    auto nationJoinRegion =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .captureScanNodeId(nationScanId)
            .joinSelector(
                algorithm,
                {"n_regionkey"},
                {"r_regionkey"},
                region,
                "",
                {"n_nationkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // Customer ⋈ (Nation ⋈ Region)
    auto customerJoinNationJoinRegion =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .joinSelector(
                algorithm,
                {"c_nationkey"},
                {"n_nationkey"},
                nationJoinRegion,
                "",
                {"c_custkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Orders (date filtered) ⋈ Customer/Nation/Region
    auto ordersJoinCustomerJoinNationJoinRegion =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .filter(orderDateFilter)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_custkey"},
                {"c_custkey"},
                customerJoinNationJoinRegion,
                "",
                {"o_orderkey", "o_orderdate"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Supplier ⋈ Nation(with name)
    auto supplierJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nationWithName,
                "",
                {"s_suppkey", "n_name"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Main pipeline:
    // Lineitem ⋈ Orders/Customer/Nation/Region ⋈ Supplier/Nation ⋈ Part
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemScanId)
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                ordersJoinCustomerJoinNationJoinRegion,
                "",
                {
                    "l_partkey",
                    "l_suppkey",
                    "o_orderdate",
                    "l_extendedprice",
                    "l_discount"
                },
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"l_suppkey"},
                {"s_suppkey"},
                supplierJoinNation,
                "",
                {
                    "n_name",
                    "o_orderdate",
                    "l_partkey",
                    "l_extendedprice",
                    "l_discount"
                },
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                part,
                "",
                {
                    "n_name",
                    "o_orderdate",
                    "l_extendedprice",
                    "l_discount"
                },
                core::JoinType::kInner)
            .project({
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as volume",
                "n_name",
                "o_orderdate"})
            .project({
                "volume",
                "(CASE WHEN n_name = 'BRAZIL' THEN volume ELSE 0.0 END) as brazil_volume",
                "year(o_orderdate) AS o_year"})
            .partialAggregation(
                {"o_year"},
                {
                    "sum(brazil_volume) as volume_brazil",
                    "sum(volume) as volume_all"
                })
            .localPartition({})
            .finalAggregation()
            .orderBy({"o_year"}, false)
            .project({"o_year", "(volume_brazil / volume_all) as mkt_share"})
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ9(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q9
    std::vector<std::string> lineitemColumns = {
        "l_suppkey",
        "l_partkey",
        "l_discount",
        "l_extendedprice",
        "l_orderkey",
        "l_quantity"};
    std::vector<std::string> partColumns = {"p_name", "p_partkey"};
    std::vector<std::string> supplierColumns = {"s_suppkey", "s_nationkey"};
    std::vector<std::string> partsuppColumns = {
        "ps_partkey", "ps_suppkey", "ps_supplycost"};
    std::vector<std::string> ordersColumns = {"o_orderkey", "o_orderdate"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};

    // Common lineitem subset used after joins
    const std::vector<std::string> lineitemCommonColumns = {
        "l_extendedprice", "l_discount", "l_quantity"};

    // RowTypes from schema helpers
    auto partType      = getPartType(partColumns);
    auto supplierType  = getSupplierType(supplierColumns);
    auto lineitemType  = getLineItemType(lineitemColumns);
    auto partsuppType  = getPartSuppType(partsuppColumns);
    auto ordersType    = getOrdersType(ordersColumns);
    auto nationType    = getNationType(nationColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId partScanId;
    PlanNodeId supplierScanId;
    PlanNodeId lineitemScanId;
    PlanNodeId partsuppScanId;
    PlanNodeId ordersScanId;
    PlanNodeId nationScanId;

    // Part: p_name LIKE '%green%'
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter("p_name like '%green%'")
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // Supplier scan
    auto supplier =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Nation scan
    auto nation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .captureScanNodeId(nationScanId)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // Lineitem ⋈ Part ⋈ Supplier
    auto lineitemJoinPartJoinSupplier =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemScanId)
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                part,
                "",
                lineitemColumns,   // keep just lineitem columns after join with part
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"l_suppkey"},
                {"s_suppkey"},
                supplier,
                "",
                mergeColumnNames(
                    lineitemColumns,
                    {"s_nationkey"}),
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);

    // Partsupp ⋈ (Lineitem⋈Part⋈Supplier)
    auto partsuppJoinLineitemJoinPartJoinSupplier =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppType)
            .captureScanNodeId(partsuppScanId)
            .joinSelector(
                algorithm,
                {"ps_partkey", "ps_suppkey"},
                {"l_partkey", "l_suppkey"},
                lineitemJoinPartJoinSupplier,
                "",
                mergeColumnNames(
                    lineitemCommonColumns,
                    {"l_orderkey", "s_nationkey", "ps_supplycost"}),
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(partsuppScanId, TpchTable::PartSupp);

    // Orders ⋈ (Partsupp⋈Lineitem⋈Part⋈Supplier) ⋈ Nation
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_orderkey"},
                {"l_orderkey"},
                partsuppJoinLineitemJoinPartJoinSupplier,
                "",
                mergeColumnNames(
                    lineitemCommonColumns,
                    {"s_nationkey", "ps_supplycost", "o_orderdate"}),
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nation,
                "",
                mergeColumnNames(
                    lineitemCommonColumns,
                    {"ps_supplycost", "o_orderdate", "n_name"}),
                core::JoinType::kInner)
            .project({
                "n_name AS nation",
                "year(o_orderdate) AS o_year",
                // Casts only to satisfy Velox DECIMAL/DOUBLE constraints
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) "
                "- CAST(ps_supplycost AS double) * CAST(l_quantity AS double) "
                "AS amount"})
            .partialAggregation(
                {"nation", "o_year"}, {"sum(amount) AS sum_profit"})
            .localPartition({})
            .finalAggregation()
            .orderBy({"nation", "o_year DESC"}, false)
            .planNode();

    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ10(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q10
    std::vector<std::string> customerColumns = {
        "c_nationkey",
        "c_custkey",
        "c_acctbal",
        "c_name",
        "c_address",
        "c_phone",
        "c_comment"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};
    std::vector<std::string> lineitemColumns = {
        "l_orderkey", "l_returnflag", "l_extendedprice", "l_discount"};
    std::vector<std::string> ordersColumns = {
        "o_orderdate", "o_orderkey", "o_custkey"};

    // RowTypes from schema helpers
    auto customerType = getCustomerType(customerColumns);
    auto nationType   = getNationType(nationColumns);
    auto lineitemType = getLineItemType(lineitemColumns);
    auto ordersType   = getOrdersType(ordersColumns);

    const std::string lineitemReturnFlagFilter = "l_returnflag = 'R'";

    std::string orderDateFilter = formatDateFilter(
        "o_orderdate",
        ordersType,
        "'1993-10-01'",
        "'1993-12-31'");

    const std::vector<std::string> customerOutputColumns = {
        "c_name", "c_acctbal", "c_phone", "c_address", "c_custkey", "c_comment"};

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId customerScanId;
    PlanNodeId nationScanId;
    PlanNodeId lineitemScanId;
    PlanNodeId ordersScanId;

    // Nation scan
    auto nation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .captureScanNodeId(nationScanId)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // Orders filtered by order date
    auto orders =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .filter(orderDateFilter)
            .captureScanNodeId(ordersScanId)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Customer ⋈ Orders ⋈ Nation
    auto partialPlan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .joinSelector(
                algorithm,
                {"c_custkey"},
                {"o_custkey"},
                orders,
                "",
                mergeColumnNames(
                    customerOutputColumns,
                    std::vector<std::string>{"c_nationkey", "o_orderkey"}),
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"c_nationkey"},
                {"n_nationkey"},
                nation,
                "",
                mergeColumnNames(
                    customerOutputColumns,
                    std::vector<std::string>{"n_name", "o_orderkey"}),
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Main plan: Lineitem (returns only) ⋈ partialPlan, then aggregate
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(lineitemReturnFlagFilter)
            .captureScanNodeId(lineitemScanId)
            .project({
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) AS part_revenue",
                "l_orderkey"})
            .joinSelector(
                algorithm,
                {"l_orderkey"},
                {"o_orderkey"},
                partialPlan,
                "",
                mergeColumnNames(
                    customerOutputColumns,
                    std::vector<std::string>{"part_revenue", "n_name"}),
                core::JoinType::kInner)
            .partialAggregation(
                {
                    "c_custkey",
                    "c_name",
                    "c_acctbal",
                    "n_name",
                    "c_address",
                    "c_phone",
                    "c_comment"},
                {"sum(part_revenue) as revenue"})
            .localPartition({})
            .finalAggregation()
            .orderBy({"revenue DESC"}, false)
            .project({
                "c_custkey",
                "c_name",
                "revenue",
                "c_acctbal",
                "n_name",
                "c_address",
                "c_phone",
                "c_comment"})
            .limit(0, 20, false)
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ11(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Column definitions.
    std::vector<std::string> partsuppColumns = {
        "ps_partkey", "ps_suppkey", "ps_availqty", "ps_supplycost"};
    std::vector<std::string> partsuppColumnsSubQuery = {
        "ps_availqty", "ps_suppkey", "ps_supplycost"};
    std::vector<std::string> supplierColumns = {"s_suppkey", "s_nationkey"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};

    // Row type definitions using schema helpers.
    auto partsuppRowType         = getPartSuppType(partsuppColumns);
    auto partsuppRowTypeSubQuery = getPartSuppType(partsuppColumnsSubQuery);
    auto supplierRowType         = getSupplierType(supplierColumns);
    auto nationRowType           = getNationType(nationColumns);

    // Filter for nation name.
    const std::string nationNameFilter = "n_name = 'GERMANY'";

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Subquery plan nodes.
    PlanNodeId partsuppScanIdSubQuery;
    PlanNodeId supplierScanIdSubQuery;
    PlanNodeId nationScanIdSubQuery;

    // Main query plan nodes.
    PlanNodeId partsuppScanId;
    PlanNodeId supplierScanId;
    PlanNodeId nationScanId;

    // ===== Subquery: compute filter_cost_qty =====

    auto nationSubQuery =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationRowType)
            .filter(nationNameFilter)
            .captureScanNodeId(nationScanIdSubQuery)
            .planNode();
    planExt.scans.emplace_back(nationScanIdSubQuery, TpchTable::Nation);

    auto supplierJoinNationSubQuery =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierRowType)
            .captureScanNodeId(supplierScanIdSubQuery)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nationSubQuery,
                "",
                {"s_suppkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanIdSubQuery, TpchTable::Supplier);

    auto subQueryPlan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppRowTypeSubQuery)
            .captureScanNodeId(partsuppScanIdSubQuery)
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplierJoinNationSubQuery,
                "",
                {"ps_availqty", "ps_suppkey", "ps_supplycost"},
                core::JoinType::kInner)
            .project({
                "CAST(ps_supplycost AS double) * "
                "CAST(ps_availqty AS double) AS product_cost_qty"})
            .partialAggregation(
                {}, {"sum(product_cost_qty) AS sum_cost_qty"})
            .localPartition({})
            .finalAggregation()
            .project({"sum_cost_qty * 0.0001 AS filter_cost_qty"})
            .planNode();
    planExt.scans.emplace_back(partsuppScanIdSubQuery, TpchTable::PartSupp);

    // ===== Main query =====

    auto nation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationRowType)
            .filter(nationNameFilter)
            .captureScanNodeId(nationScanId)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    auto supplierJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierRowType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nation,
                "",
                {"s_suppkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppRowType)
            .captureScanNodeId(partsuppScanId)
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplierJoinNation,
                "",
                {"ps_partkey", "ps_availqty", "ps_supplycost"},
                core::JoinType::kInner)
            .project({
                "CAST(ps_supplycost AS double) * "
                "CAST(ps_availqty AS double) AS product_cost_qty",
                "ps_partkey"})
            .partialAggregation(
                {"ps_partkey"}, {"sum(product_cost_qty) AS value"})
            .localPartition({"ps_partkey"})
            .finalAggregation()
            .nestedLoopJoin(
                subQueryPlan,
                {"ps_partkey", "value", "filter_cost_qty"})
            .filter("value > filter_cost_qty")
            .project({"ps_partkey", "value"})
            .orderBy({"value DESC"}, false)
            .planNode();

    planExt.scans.emplace_back(partsuppScanId, TpchTable::PartSupp);
    planExt.plan = plan.node;

    return planExt;
}

// Avoid IN(...) to not trigger "complex literals requires a memory pool"
PlanExt getMyQ12(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q12
    std::vector<std::string> ordersColumns = {"o_orderkey", "o_orderpriority"};
    std::vector<std::string> lineitemColumns = {
        "l_receiptdate",
        "l_orderkey",
        "l_commitdate",
        "l_shipmode",
        "l_shipdate"};

    // Row types from schema helpers
    auto ordersType   = getOrdersType(ordersColumns);
    auto lineitemType = getLineItemType(lineitemColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId ordersScanId;
    PlanNodeId lineitemScanId;

    // Date filters, same semantics as original
    const std::string receiptDateFilter = formatDateFilter(
        "l_receiptdate", lineitemType, "'1994-01-01'", "'1994-12-31'");
    const std::string shipDateFilter = formatDateFilter(
        "l_shipdate", lineitemType, "", "'1995-01-01'");
    const std::string commitDateFilter = formatDateFilter(
        "l_commitdate", lineitemType, "", "'1995-01-01'");

    // Avoid IN(...) to not trigger "complex literals requires a memory pool"
    const std::string shipModeFilter =
        "l_shipmode = 'MAIL' OR l_shipmode = 'SHIP'";

    // Lineitem branch with all filters applied
    auto lineitem =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(receiptDateFilter)
            .filter(shipModeFilter)
            .filter(shipDateFilter)
            .filter(commitDateFilter)
            .filter("l_commitdate < l_receiptdate")
            .filter("l_shipdate < l_commitdate")
            .captureScanNodeId(lineitemScanId)
            .planNode();
    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);

    // Orders scan and join with filtered lineitems
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_orderkey"},
                {"l_orderkey"},
                lineitem,
                "",
                {"l_shipmode", "o_orderpriority"},
                core::JoinType::kInner)
            .project({
                "l_shipmode",
                "(CASE WHEN o_orderpriority = '1-URGENT' "
                "OR o_orderpriority = '2-HIGH' "
                "THEN 1 ELSE 0 END) AS high_line_count_partial",
                "(CASE WHEN o_orderpriority <> '1-URGENT' "
                "AND o_orderpriority <> '2-HIGH' "
                "THEN 1 ELSE 0 END) AS low_line_count_partial"})
            .partialAggregation(
                {"l_shipmode"},
                {
                    "sum(high_line_count_partial) as high_line_count",
                    "sum(low_line_count_partial) as low_line_count"
                })
            .localPartition({})
            .finalAggregation()
            .orderBy({"l_shipmode"}, false)
            .planNode();

    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ13(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q13
    std::vector<std::string> ordersColumns = {
        "o_custkey", "o_comment", "o_orderkey"};
    std::vector<std::string> customerColumns = {"c_custkey"};

    // Row types from schema helpers
    auto ordersType    = getOrdersType(ordersColumns);
    auto customerType  = getCustomerType(customerColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId customerScanId;
    PlanNodeId ordersScanId;

    // Customer scan
    auto customers =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Orders with comment filter, right-joined to customers
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .filter("o_comment not like '%special%requests%'")
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_custkey"},
                {"c_custkey"},
                customers,
                "",
                {"c_custkey", "o_orderkey"},
                core::JoinType::kRight)
            .partialAggregation(
                {"c_custkey"}, {"count(o_orderkey) as c_count"})
            .localPartition({})
            .finalAggregation()
            .singleAggregation(
                {"c_count"}, {"count(0) as custdist"})
            .orderBy({"custdist DESC", "c_count DESC"}, false)
            .planNode();

    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ14(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q14
    std::vector<std::string> lineitemColumns = {
        "l_partkey", "l_extendedprice", "l_discount", "l_shipdate"};
    std::vector<std::string> partColumns = {"p_partkey", "p_type"};

    // Row types from schema helpers
    auto lineitemType = getLineItemType(lineitemColumns);
    auto partType     = getPartType(partColumns);

    // Date filter: 1995-09-01 to 1995-09-30
    std::string shipDateFilter = formatDateFilter(
        "l_shipdate",
        lineitemType,
        "'1995-09-01'",
        "'1995-09-30'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId partScanId;

    // Part scan
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // Main plan: Lineitem (date filtered) ⋈ Part, then promo revenue ratio
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanId)
            .project({
                // Same expression as original, but casted to double to avoid
                // DECIMAL/DOUBLE issues in Velox
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as part_revenue",
                "l_shipdate",
                "l_partkey"})
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                part,
                "",
                {"part_revenue", "p_type"},
                core::JoinType::kInner)
            .project({
                "(CASE WHEN (p_type LIKE 'PROMO%') "
                "THEN part_revenue ELSE 0.0 END) as filter_revenue",
                "part_revenue"})
            .partialAggregation(
                {},
                {
                    "sum(part_revenue) as total_revenue",
                    "sum(filter_revenue) as total_promo_revenue"
                })
            .localPartition({})
            .finalAggregation()
            .project({
                "100.00 * total_promo_revenue/total_revenue as promo_revenue"})
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ15(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q15
    std::vector<std::string> lineitemColumns = {
        "l_suppkey", "l_shipdate", "l_extendedprice", "l_discount"};
    std::vector<std::string> supplierColumns = {
        "s_suppkey", "s_name", "s_address", "s_phone"};

    // Row types from schema helpers
    auto lineitemType  = getLineItemType(lineitemColumns);
    auto supplierType  = getSupplierType(supplierColumns);

    // Ship date filter: 1996-01-01 to 1996-03-31
    std::string shipDateFilter = formatDateFilter(
        "l_shipdate",
        lineitemType,
        "'1996-01-01'",
        "'1996-03-31'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanIdSubQuery;
    PlanNodeId lineitemScanId;
    PlanNodeId supplierScanId;

    // Subquery 1: compute global max(total_revenue) across suppliers
    auto maxRevenue =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanId)
            .project({
                "l_suppkey",
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as part_revenue"})
            .partialAggregation(
                {"l_suppkey"}, {"sum(part_revenue) as total_revenue"})
            .localPartition({})
            .finalAggregation()
            .singleAggregation(
                {}, {"max(total_revenue) as max_revenue"})
            .planNode();
    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);

    // Subquery 2: total_revenue per supplier_no, then join to maxRevenue
    auto supplierWithMaxRevenue =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanIdSubQuery)
            .project({
                "l_suppkey as supplier_no",
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as part_revenue"})
            .partialAggregation(
                {"supplier_no"}, {"sum(part_revenue) as total_revenue"})
            .localPartition({})
            .finalAggregation()
            .joinSelector(
                algorithm,
                {"total_revenue"},
                {"max_revenue"},
                maxRevenue,
                "",
                {"supplier_no", "total_revenue"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(lineitemScanIdSubQuery, TpchTable::LineItem);

    // Final plan: Supplier ⋈ supplierWithMaxRevenue
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_suppkey"},
                {"supplier_no"},
                supplierWithMaxRevenue,
                "",
                {"s_suppkey", "s_name", "s_address", "s_phone", "total_revenue"},
                core::JoinType::kInner)
            .orderBy({"s_suppkey"}, false)
            .planNode();

    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ16(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q16
    std::vector<std::string> partColumns = {
        "p_brand", "p_type", "p_size", "p_partkey"};
    std::vector<std::string> supplierColumns = {"s_suppkey", "s_comment"};
    std::vector<std::string> partsuppColumns = {"ps_partkey", "ps_suppkey"};

    // Row types from schema helpers
    auto partType     = getPartType(partColumns);
    auto supplierType = getSupplierType(supplierColumns);
    auto partsuppType = getPartSuppType(partsuppColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId partScanId;
    PlanNodeId supplierScanId;
    PlanNodeId partsuppScanId;

    // Part scan with filters:
    // p_size IN (49, 14, 23, 45, 19, 3, 36, 9)
    // p_type NOT LIKE 'MEDIUM POLISHED%'
    // p_brand <> 'Brand#45'
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter(
                "p_size = 49 OR p_size = 14 OR p_size = 23 OR p_size = 45 "
                "OR p_size = 19 OR p_size = 3 OR p_size = 36 OR p_size = 9")
            .filter("p_type NOT LIKE 'MEDIUM POLISHED%'")
            .filter("p_brand <> 'Brand#45'")
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // Supplier scan with comment filter
    auto supplier =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .filter("s_comment LIKE '%Customer%Complaints%'")
            .captureScanNodeId(supplierScanId)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Main pipeline:
    // PartSupp ⋈ Part, then null-aware anti join against Supplier,
    // then distinct ps_suppkey per (brand,type,size), then count.
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppType)
            .captureScanNodeId(partsuppScanId)
            .joinSelector(
                algorithm,
                {"ps_partkey"},
                {"p_partkey"},
                part,
                "",
                {"ps_suppkey", "p_brand", "p_type", "p_size"},
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplier,
                "",
                {"ps_suppkey", "p_brand", "p_type", "p_size"},
                core::JoinType::kAnti,
                true /* nullAware */)
            // Empty aggregate: distinct (p_brand, p_type, p_size, ps_suppkey)
            .partialAggregation(
                {"p_brand", "p_type", "p_size", "ps_suppkey"}, {})
            .localPartition({"p_brand", "p_type", "p_size", "ps_suppkey"})
            .finalAggregation()
            // Count distinct suppliers per (brand,type,size)
            .partialAggregation(
                {"p_brand", "p_type", "p_size"},
                {"count(ps_suppkey) as supplier_cnt"})
            .localPartition({})
            .finalAggregation()
            .orderBy(
                {"supplier_cnt DESC", "p_brand", "p_type", "p_size"}, false)
            .planNode();

    planExt.scans.emplace_back(partsuppScanId, TpchTable::PartSupp);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ17(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q17
    std::vector<std::string> lineitemColumns = {
        "l_partkey", "l_extendedprice", "l_quantity"};
    std::vector<std::string> partColumns = {
        "p_partkey", "p_brand", "p_container"};

    // Row types from schema helpers
    auto lineitemType = getLineItemType(lineitemColumns);
    auto partType     = getPartType(partColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId lineitemAggScanId;
    PlanNodeId partScanId;
    PlanNodeId partAggScanId;

    // Part: filtered by brand and container
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter("p_brand = 'Brand#23'")
            .filter("p_container = 'MED BOX'")
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // PartAgg: same part table, no filters (used only to ensure join key presence)
    auto partAgg =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .captureScanNodeId(partAggScanId)
            .planNode();
    planExt.scans.emplace_back(partAggScanId, TpchTable::Part);

    // Lineitem ⋈ filtered Part, keeping quantity and price
    auto lineitemJoinPart =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemScanId)
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                part,
                "",
                {"l_quantity", "p_partkey", "l_extendedprice"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);

    // Aggregation branch: Lineitem ⋈ PartAgg → avg quantity per part
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemAggScanId)
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                partAgg,
                "",
                {"l_partkey", "l_quantity"},
                core::JoinType::kInner)
            .partialAggregation({"l_partkey"}, {"avg(l_quantity) as avg_"})
            .localPartition({"l_partkey"})
            .finalAggregation()
            // Join with lineitemJoinPart, keep only rows with l_quantity < 0.2 * avg_
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                lineitemJoinPart,
                // Casts avoid DECIMAL * DOUBLE issues:
                "CAST(l_quantity AS double) < 0.2 * CAST(avg_ AS double)",
                {"l_extendedprice"},
                core::JoinType::kInner)
            // Cast price before aggregation to avoid DECIMAL/DOUBLE trouble later
            .project({
                "CAST(l_extendedprice AS double) as l_extendedprice"})
            .partialAggregation(
                {}, {"sum(l_extendedprice) as partial_sum"})
            .localPartition({})
            .finalAggregation()
            .project({"(partial_sum / 7.0) as avg_yearly"})
            .planNode();

    planExt.scans.emplace_back(lineitemAggScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ18(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q18
    std::vector<std::string> lineitemColumns = {"l_orderkey", "l_quantity"};
    std::vector<std::string> ordersColumns = {
        "o_orderkey", "o_custkey", "o_orderdate", "o_totalprice"};
    std::vector<std::string> customerColumns = {"c_name", "c_custkey"};

    // Row types from schema helpers
    auto lineitemType = getLineItemType(lineitemColumns);
    auto ordersType   = getOrdersType(ordersColumns);
    auto customerType = getCustomerType(customerColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId customerScanId;
    PlanNodeId ordersScanId;
    PlanNodeId lineitemScanId;

    // bigOrders: sum quantity per order, then filter > 300
    auto bigOrders =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .captureScanNodeId(lineitemScanId)
            .partialAggregation(
                {"l_orderkey"}, {"sum(l_quantity) AS quantity"})
            .localPartition({"l_orderkey"})
            .finalAggregation()
            // Cast to avoid DECIMAL vs DOUBLE comparison issues
            .filter("CAST(quantity AS double) > 300.0")
            .planNode();
    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);

    // Customer scan
    auto customers =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            .captureScanNodeId(customerScanId)
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Orders ⋈ bigOrders ⋈ Customers, then sort and top 100
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_orderkey"},
                {"l_orderkey"},
                bigOrders,
                "",
                {
                    "o_orderkey",
                    "o_custkey",
                    "o_orderdate",
                    "o_totalprice",
                    "l_orderkey",
                    "quantity"
                },
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"o_custkey"},
                {"c_custkey"},
                customers,
                "",
                {
                    "c_name",
                    "c_custkey",
                    "o_orderkey",
                    "o_orderdate",
                    "o_totalprice",
                    "quantity"
                },
                core::JoinType::kInner)
            .localPartition({})
            .orderBy({"o_totalprice DESC", "o_orderdate"}, false)
            .limit(0, 100, false)
            .planNode();

    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ19(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q19
    std::vector<std::string> lineitemColumns = {
        "l_partkey",
        "l_shipmode",
        "l_shipinstruct",
        "l_extendedprice",
        "l_discount",
        "l_quantity"};
    std::vector<std::string> partColumns = {
        "p_partkey", "p_brand", "p_container", "p_size"};

    // Row types from schema helpers
    auto lineitemType = getLineItemType(lineitemColumns);
    auto partType     = getPartType(partColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId partScanId;

    // Filters (IN(...) rewritten as OR to avoid "complex literal" parsing)
    const std::string shipModeFilter =
        "l_shipmode = 'AIR' OR l_shipmode = 'AIR REG'";
    const std::string shipInstructFilter =
        "(l_shipinstruct = 'DELIVER IN PERSON')";

    // Join filter, same logic as original, but:
    //  - p_container IN (...) rewritten as OR chains
    //  - l_quantity BETWEEN ... written with CAST to double
    const std::string joinFilterExpr =
        "((p_brand = 'Brand#12')"
        " AND (CAST(l_quantity AS double) between 1.0 and 11.0)"
        " AND (p_container = 'SM CASE'"
        "      OR p_container = 'SM BOX'"
        "      OR p_container = 'SM PACK'"
        "      OR p_container = 'SM PKG')"
        " AND (p_size BETWEEN 1 AND 5))"
        " OR ((p_brand = 'Brand#23')"
        " AND (p_container = 'MED BAG'"
        "      OR p_container = 'MED BOX'"
        "      OR p_container = 'MED PKG'"
        "      OR p_container = 'MED PACK')"
        " AND (CAST(l_quantity AS double) between 10.0 and 20.0)"
        " AND (p_size BETWEEN 1 AND 10))"
        " OR ((p_brand = 'Brand#34')"
        " AND (p_container = 'LG CASE'"
        "      OR p_container = 'LG BOX'"
        "      OR p_container = 'LG PACK'"
        "      OR p_container = 'LG PKG')"
        " AND (CAST(l_quantity AS double) between 20.0 and 30.0)"
        " AND (p_size BETWEEN 1 AND 15))";

    // Part scan
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // Main pipeline:
    // Lineitem filtered by shipmode & shipinstruct
    //  → project part_revenue
    //  → join with Part using joinFilterExpr
    //  → aggregate total revenue
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipModeFilter)
            .filter(shipInstructFilter)
            .captureScanNodeId(lineitemScanId)
            .project({
                "CAST(l_extendedprice AS double) * "
                "(1.0 - CAST(l_discount AS double)) as part_revenue",
                "l_shipmode",
                "l_shipinstruct",
                "l_partkey",
                "l_quantity"})
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                part,
                joinFilterExpr,
                {"part_revenue"},
                core::JoinType::kInner)
            .partialAggregation(
                {}, {"sum(part_revenue) as revenue"})
            .localPartition({})
            .finalAggregation()
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ20(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns used in Q20
    std::vector<std::string> lineitemColumns = {
        "l_shipdate", "l_suppkey", "l_partkey", "l_quantity"};
    std::vector<std::string> partColumns = {"p_partkey", "p_name"};
    std::vector<std::string> supplierColumns = {
        "s_nationkey", "s_address", "s_name", "s_suppkey"};
    std::vector<std::string> partsuppColumns = {
        "ps_availqty", "ps_partkey", "ps_suppkey"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};

    // Row types from schema helpers
    auto lineitemType = getLineItemType(lineitemColumns);
    auto partType     = getPartType(partColumns);
    auto supplierType = getSupplierType(supplierColumns);
    auto partsuppType = getPartSuppType(partsuppColumns);
    auto nationType   = getNationType(nationColumns);

    // Date filter for lineitem
    std::string shipDateFilter = formatDateFilter(
        "l_shipdate",
        lineitemType,
        "'1994-01-01'",
        "'1994-12-31'");

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId lineitemScanId;
    PlanNodeId partScanId;
    PlanNodeId partAggScanId;
    PlanNodeId supplierScanId;
    PlanNodeId partsuppScanId;
    PlanNodeId nationScanId;

    // Part scan: p_name LIKE 'forest%'
    auto part =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter("p_name like 'forest%'")
            .captureScanNodeId(partScanId)
            .planNode();
    planExt.scans.emplace_back(partScanId, TpchTable::Part);

    // PartAgg: same filter, separate branch
    auto partAgg =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partType)
            .filter("p_name like 'forest%'")
            .captureScanNodeId(partAggScanId)
            .planNode();
    planExt.scans.emplace_back(partAggScanId, TpchTable::Part);

    // Nation = 'CANADA'
    auto nation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .filter("n_name = 'CANADA'")
            .captureScanNodeId(nationScanId)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // PartSupp ⋈ Part (forest), left semi filter
    auto partsuppJoinPart =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(partsuppType)
            .captureScanNodeId(partsuppScanId)
            .joinSelector(
                algorithm,
                {"ps_partkey"},
                {"p_partkey"},
                part,
                "",
                {"ps_partkey", "ps_suppkey", "ps_availqty"},
                core::JoinType::kLeftSemiFilter)
            .planNode();
    planExt.scans.emplace_back(partsuppScanId, TpchTable::PartSupp);

    // Supplier ⋈ Nation
    auto supplierJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nation,
                "",
                {"s_name", "s_address", "s_suppkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Main pipeline
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemType)
            .filter(shipDateFilter)
            .captureScanNodeId(lineitemScanId)
            .joinSelector(
                algorithm,
                {"l_partkey"},
                {"p_partkey"},
                partAgg,
                "",
                {"l_partkey", "l_suppkey", "l_quantity"},
                core::JoinType::kInner)
            .partialAggregation(
                {"l_partkey", "l_suppkey"},
                {"sum(l_quantity) AS sum_qty"})
            .localPartition({"l_partkey", "l_suppkey"})
            .finalAggregation()
            .project({
                "l_partkey",
                "l_suppkey",
                // cast to avoid DECIMAL * DOUBLE issues
                "0.5 * CAST(sum_qty AS double) AS filter_qty"})
            .joinSelector(
                algorithm,
                {"l_partkey", "l_suppkey"},
                {"ps_partkey", "ps_suppkey"},
                partsuppJoinPart,
                // cast to keep comparison type-safe
                "CAST(ps_availqty AS double) > filter_qty",
                {"ps_suppkey"},
                core::JoinType::kInner)
            .joinSelector(
                algorithm,
                {"ps_suppkey"},
                {"s_suppkey"},
                supplierJoinNation,
                "",
                {"s_name", "s_address"},
                core::JoinType::kRightSemiFilter)
            .orderBy({"s_name"}, false)
            .planNode();

    planExt.scans.emplace_back(lineitemScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getMyQ21(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Column sets matching the original query
    std::vector<std::string> supplierColumns = {
        "s_nationkey", "s_name", "s_suppkey"};
    std::vector<std::string> lineitemColumnsWithDates = {
        "l_suppkey", "l_commitdate", "l_orderkey", "l_receiptdate"};
    std::vector<std::string> lineitemColumns = {
        "l_suppkey", "l_orderkey"};
    std::vector<std::string> ordersColumns = {
        "o_orderkey", "o_orderstatus"};
    std::vector<std::string> nationColumns = {"n_nationkey", "n_name"};

    // Row types from schema helpers
    auto supplierType         = getSupplierType(supplierColumns);
    auto lineitemWithDatesType = getLineItemType(lineitemColumnsWithDates);
    auto lineitemSimpleType   = getLineItemType(lineitemColumns);
    auto ordersType           = getOrdersType(ordersColumns);
    auto nationType           = getNationType(nationColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId supplierScanId;
    PlanNodeId lineitem1ScanId;
    PlanNodeId lineitem2ScanId;
    PlanNodeId lineitem3ScanId;
    PlanNodeId ordersScanId;
    PlanNodeId nationScanId;

    const std::string receiptCommitFilter = "l_receiptdate > l_commitdate";

    // lineitem3: late shipments for anti-join later
    auto lineitem3 =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemWithDatesType)
            .filter(receiptCommitFilter)
            .captureScanNodeId(lineitem3ScanId)
            .project({
                "l_orderkey as l_orderkey_3",
                "l_suppkey as l_suppkey_3"})
            .planNode();
    planExt.scans.emplace_back(lineitem3ScanId, TpchTable::LineItem);

    // Nation = 'SAUDI ARABIA'
    auto nation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(nationType)
            .filter("n_name = 'SAUDI ARABIA'")
            .captureScanNodeId(nationScanId)
            .planNode();
    planExt.scans.emplace_back(nationScanId, TpchTable::Nation);

    // Supplier ⋈ Nation
    auto supplierJoinNation =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(supplierType)
            .captureScanNodeId(supplierScanId)
            .joinSelector(
                algorithm,
                {"s_nationkey"},
                {"n_nationkey"},
                nation,
                "",
                {"s_suppkey", "s_name", "s_nationkey"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(supplierScanId, TpchTable::Supplier);

    // Lineitem (late) ⋈ supplierJoinNation
    auto lineitemJoinSupplier =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemWithDatesType)
            .filter(receiptCommitFilter)
            .captureScanNodeId(lineitem1ScanId)
            .project({
                "l_orderkey as l_orderkey_1",
                "l_suppkey as l_suppkey_1"})
            .joinSelector(
                algorithm,
                {"l_suppkey_1"},
                {"s_suppkey"},
                supplierJoinNation,
                "",
                {"l_orderkey_1", "s_nationkey", "l_suppkey_1", "s_name"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(lineitem1ScanId, TpchTable::LineItem);

    // Orders (status F) ⋈ lineitemJoinSupplier
    auto ordersJoinLineitem1 =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .filter("o_orderstatus = 'F'")
            .captureScanNodeId(ordersScanId)
            .joinSelector(
                algorithm,
                {"o_orderkey"},
                {"l_orderkey_1"},
                lineitemJoinSupplier,
                "",
                {"s_nationkey", "l_orderkey_1", "l_suppkey_1", "s_name"},
                core::JoinType::kInner)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Final pipeline:
    //  lineitem2 (all items) → join with ordersJoinLineitem1 using right semi,
    //  then anti-join with lineitem3 to exclude other late suppliers.
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(lineitemSimpleType)
            .captureScanNodeId(lineitem2ScanId)
            .project({
                "l_orderkey as l_orderkey_2",
                "l_suppkey as l_suppkey_2"})
            .joinSelector(
                algorithm,
                {"l_orderkey_2"},
                {"l_orderkey_1"},
                ordersJoinLineitem1,
                "l_suppkey_2 <> l_suppkey_1",
                {"l_orderkey_1", "l_suppkey_1", "s_name"},
                core::JoinType::kRightSemiFilter)
            .joinSelector(
                algorithm,
                {"l_orderkey_1"},
                {"l_orderkey_3"},
                lineitem3,
                "l_suppkey_3 <> l_suppkey_1",
                {"s_name"},
                core::JoinType::kAnti,
                false /* nullAware */)
            .partialAggregation(
                {"s_name"}, {"count(1) as numwait"})
            .localPartition({})
            .finalAggregation()
            .orderBy({"numwait DESC", "s_name"}, false)
            .limit(0, 100, false)
            .planNode();

    planExt.scans.emplace_back(lineitem2ScanId, TpchTable::LineItem);
    planExt.plan = plan.node;

    return planExt;
}

// FIX: cast c_acctbal to double so we compare double vs double
PlanExt getMyQ22(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // Columns for Q22
    std::vector<std::string> ordersColumns = {"o_custkey"};
    std::vector<std::string> customerColumns = {"c_acctbal", "c_phone"};
    std::vector<std::string> customerColumnsWithKey = {
        "c_custkey", "c_acctbal", "c_phone"};

    // Row types from schema helpers
    auto ordersType          = getOrdersType(ordersColumns);
    auto customerType        = getCustomerType(customerColumns);
    auto customerTypeWithKey = getCustomerType(customerColumnsWithKey);

    // Phone filter: substr(c_phone,1,2) IN ('13','31','23','29','30','18','17')
    // rewritten as OR-chain to avoid complex-literal parsing problems
    const std::string phoneFilter =
        "substr(c_phone, 1, 2) = '13' OR "
        "substr(c_phone, 1, 2) = '31' OR "
        "substr(c_phone, 1, 2) = '23' OR "
        "substr(c_phone, 1, 2) = '29' OR "
        "substr(c_phone, 1, 2) = '30' OR "
        "substr(c_phone, 1, 2) = '18' OR "
        "substr(c_phone, 1, 2) = '17'";

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId customerScanId;
    PlanNodeId customerScanIdWithKey;
    PlanNodeId ordersScanId;

    // Orders scan
    auto orders =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(ordersType)
            .captureScanNodeId(ordersScanId)
            .planNode();
    planExt.scans.emplace_back(ordersScanId, TpchTable::Orders);

    // Subquery: average account balance for customers with acctbal>0 and matching country codes
    auto customerAvgAccountBalance =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerType)
            // FIX 1: cast c_acctbal to double so we compare double vs double
            .filter("CAST(c_acctbal AS double) > 0.0")
            .filter(phoneFilter)
            .captureScanNodeId(customerScanId)
            .partialAggregation({}, {"avg(c_acctbal) as avg_acctbal"})
            .localPartition({})
            .finalAggregation()
            .planNode();
    planExt.scans.emplace_back(customerScanId, TpchTable::Customer);

    // Main pipeline
    auto plan =
        JoinablePlanBuilder(gen)
            .filtersAsNode(filtersAsNode)
            .tableScan(customerTypeWithKey)
            .filter(phoneFilter)
            .captureScanNodeId(customerScanIdWithKey)
            // Cross join with single-row avg result
            .nestedLoopJoin(
                customerAvgAccountBalance,
                {"c_acctbal", "avg_acctbal", "c_custkey", "c_phone"})
            // FIX 2: also cast both sides here to keep it clearly double vs double
            .filter("CAST(c_acctbal AS double) > CAST(avg_acctbal AS double)")
            // Anti join against orders on custkey
            .joinSelector(
                algorithm,
                {"c_custkey"},
                {"o_custkey"},
                orders,
                "",
                {"c_acctbal", "c_phone"},
                core::JoinType::kAnti,
                false /* nullAware */)
            .project({
                "substr(c_phone, 1, 2) AS country_code",
                "c_acctbal"})
            .partialAggregation(
                {"country_code"},
                {
                    "count(0) AS numcust",
                    "sum(c_acctbal) AS totacctbal"
                })
            .localPartition({})
            .finalAggregation()
            .orderBy({"country_code"}, false)
            .planNode();

    planExt.scans.emplace_back(customerScanIdWithKey, TpchTable::Customer);
    planExt.plan = plan.node;

    return planExt;
}


std::vector<std::string> mergeColumnNames(
    const std::vector<std::string> &firstColumnVector,
    const std::vector<std::string> &secondColumnVector)
{
    std::vector<std::string> mergedColumnVector = std::move(firstColumnVector);
    mergedColumnVector.insert(
        mergedColumnVector.end(),
        secondColumnVector.begin(),
        secondColumnVector.end());
    return mergedColumnVector;
};

/// DWRF does not support Date type and Varchar is used.
/// Return the Date filter expression as per data format.
std::string formatDateFilter(
    const std::string& stringDate,
    const RowTypePtr& rowType,
    const std::string& lowerBound,
    const std::string& upperBound) {
  bool isDwrf = rowType->findChild(stringDate)->isVarchar();
  auto suffix = isDwrf ? "" : "::DATE";

  if (!lowerBound.empty() && !upperBound.empty()) {
    return fmt::format(
        "{} between {}{} and {}{}",
        stringDate,
        lowerBound,
        suffix,
        upperBound,
        suffix);
  } else if (!lowerBound.empty()) {
    return fmt::format("{} > {}{}", stringDate, lowerBound, suffix);
  } else if (!upperBound.empty()) {
    return fmt::format("{} < {}{}", stringDate, upperBound, suffix);
  }

  VELOX_FAIL(
      "Date range check expression must have either a lower or an upper bound");
}