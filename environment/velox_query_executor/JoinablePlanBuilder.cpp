#include "JoinablePlanBuilder.h"


// Join Selector implementation
JoinablePlanBuilder& JoinablePlanBuilder::joinSelector(
    JoinAlgorithm algorithm,
    const std::vector<std::string>& leftKeys,
    const std::vector<std::string>& rightKeys,
    // const core::PlanNodePtr& build,
    const JoinableNode& build,
    const std::string& filter,
    const std::vector<std::string>& outputLayout,
    core::JoinType joinType,
    bool nullAware)
{
    switch (algorithm) {
        case JoinAlgorithm::Hash:
            return this->hashJoin(
                leftKeys, rightKeys, build.node, filter, outputLayout, joinType, nullAware);

        case JoinAlgorithm::Merge:
            return this->mergeJoin(
                leftKeys, rightKeys, build, filter, outputLayout, joinType);

        default:
            // for now I am just defaulting to not doing anything
            return *this;
    }
}

// Table Scan overloads
JoinablePlanBuilder& JoinablePlanBuilder::tableScan(
    const RowTypePtr& outputType,
    const std::vector<std::string>& subfieldFilters,
    const std::string& remainingFilter,
    const RowTypePtr& dataColumns,
    const connector::ColumnHandleMap& assignments)
{
    builder_.tableScan(outputType, subfieldFilters, remainingFilter, dataColumns, assignments);
    clearSorted();
    return *this;
}

JoinablePlanBuilder& JoinablePlanBuilder::tableScan(
    const std::string& tableName,
    const RowTypePtr& outputType,
    const std::unordered_map<std::string, std::string>& columnAliases,
    const std::vector<std::string>& subfieldFilters,
    const std::string& remainingFilter,
    const RowTypePtr& dataColumns,
    const connector::ColumnHandleMap& assignments)
{
    builder_.tableScan(tableName, outputType, columnAliases, subfieldFilters, remainingFilter, dataColumns, assignments);
    clearSorted();
    return *this;
}


// planNode forwarder
JoinableNode JoinablePlanBuilder::planNode() {
    auto n = builder_.planNode();
    JoinableNode jn(n);
    jn.isSorted = isSorted_;
    jn.sortedKeys = sortedKeys_;
    return jn;
}


// Filter forwarder
JoinablePlanBuilder& JoinablePlanBuilder::filter(const std::string& filter)
{
    builder_.filter(filter);
    return *this;
}


// Project forwarder
JoinablePlanBuilder& JoinablePlanBuilder::project(const std::vector<std::string>& projections) {
    builder_.project(projections);
    clearSorted();
    return *this;
}


// Hash Join forwarder
JoinablePlanBuilder& JoinablePlanBuilder::hashJoin(
    const std::vector<std::string>& leftKeys,
    const std::vector<std::string>& rightKeys,
    const core::PlanNodePtr& build,
    const std::string& filter,
    const std::vector<std::string>& outputLayout,
    core::JoinType joinType,
    bool nullAware)
{
    builder_.hashJoin(leftKeys, rightKeys, build, filter, outputLayout, joinType, nullAware);
    clearSorted();
    return *this;
}


// Nested Loop Join overloads
JoinablePlanBuilder& JoinablePlanBuilder::nestedLoopJoin(
    // const core::PlanNodePtr& right,
    const JoinableNode& right,
    const std::vector<std::string>& outputLayout,
    core::JoinType joinType)
{
    builder_.nestedLoopJoin(right.node, outputLayout, joinType);
    clearSorted();
    return *this;
}

JoinablePlanBuilder& JoinablePlanBuilder::nestedLoopJoin(
    // const core::PlanNodePtr& right,
    const JoinableNode& right,
    const std::string& joinCondition,
    const std::vector<std::string>& outputLayout,
    core::JoinType joinType)
{
    builder_.nestedLoopJoin(right.node, joinCondition, outputLayout, joinType);
    clearSorted();
    return *this;
}


// Merge Join overloads
// this one is the deafult provided by the velox library
JoinablePlanBuilder& JoinablePlanBuilder::mergeJoin(
    const std::vector<std::string>& leftKeys,
    const std::vector<std::string>& rightKeys,
    const JoinableNode& build,
    // const PlanNodePtr& build,
    const std::string& filter,
    const std::vector<std::string>& outputLayout,
    core::JoinType joinType)
{
    if (!(isSorted_ && isPrefix(sortedKeys_, leftKeys))) {
        // localPartition(leftKeys);
        orderBy(leftKeys, false);
        markSorted(leftKeys);
    }

    core::PlanNodePtr rightNode = build.node;
    // Need to sort the build side
    if (!(build.isSorted && isPrefix(build.sortedKeys, rightKeys))) {
        JoinablePlanBuilder rightSorter(idGen_, build.node);
        // rightSorter.localPartition(rightKeys);
        rightSorter.orderBy(rightKeys, false);
        auto sortedRight = rightSorter.planNode();
        rightNode = sortedRight.node;
    }

    // Now do merge join
    builder_.mergeJoin(leftKeys, rightKeys, rightNode, filter, outputLayout, joinType);
    // Merge join produces sorted output on left keys
    markSorted(leftKeys);

    return *this;
}


// Local Partition overloads
// This one is an unnecessary overload, keeping it for archive
// JoinablePlanBuilder& JoinablePlanBuilder::localPartition(
//     const std::vector<std::string>& keys,
//     const std::vector<core::PlanNodePtr>& sources)
// {
//     builder_.localPartition(keys, sources);
//     clearSorted();
//     return *this;
// }

JoinablePlanBuilder& JoinablePlanBuilder::localPartition(const std::vector<std::string>& keys)
{
    builder_.localPartition(keys);
    clearSorted();
    return *this;
}

JoinablePlanBuilder& JoinablePlanBuilder::localPartition(
    int numBuckets,
    const std::vector<column_index_t>& bucketChannels,
    const std::vector<VectorPtr>& constValues)
{
    builder_.localPartition(numBuckets, bucketChannels, constValues);
    clearSorted();
    return *this;
}


// Order By forwarder
JoinablePlanBuilder& JoinablePlanBuilder::orderBy(
    const std::vector<std::string>& keys,
    bool isPartial)
{
    builder_.orderBy(keys, isPartial);
    markSorted(keys);
    return *this;
}

// Limit forwarder
JoinablePlanBuilder& JoinablePlanBuilder::limit(int64_t offset, int64_t count, bool isPartial)
{
    builder_.limit(offset, count, isPartial);
    clearSorted();
    return *this;
}


// Final Aggregation overload
JoinablePlanBuilder& JoinablePlanBuilder::finalAggregation()
{
    builder_.finalAggregation();
    clearSorted();
    return *this;
}


// Private helpers for keeping track of sortedness
void JoinablePlanBuilder::markSorted(const std::vector<std::string> &keys)
{
    isSorted_ = true;
    sortedKeys_ = keys;
}

void JoinablePlanBuilder::clearSorted()
{
    isSorted_ = false;
    sortedKeys_.clear();
}

bool JoinablePlanBuilder::isPrefix(const std::vector<std::string>& full, const std::vector<std::string>& prefix) const 
{
    if (prefix.size() > full.size()) {
        return false;
    }
    for (size_t i = 0; i < prefix.size(); i++) {
        if (full[i] != prefix[i]) {
            return false;
        }
    }
    return true;
}