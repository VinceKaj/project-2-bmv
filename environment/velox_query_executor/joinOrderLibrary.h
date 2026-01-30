#pragma once
#include <string>
#include <vector>
#include <functional>
#include "velox/vector/BaseVector.h"
#include "velox/exec/tests/utils/PlanBuilder.h"
#include "JoinablePlanBuilder.h"
#include "imdbTableSchema.h"

using namespace facebook::velox::core;
using namespace facebook::velox::exec::test;


// Declarations for IMDb / Job Order Benchmark queries
PlanExt getIMDbQ1(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ2(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ3(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ4(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ5(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ6(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ7(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ8(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ9(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ10(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ11(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ12(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ13(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ14(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ15(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ16(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ17(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ18(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ19(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);
PlanExt getIMDbQ20(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm);


// List of available queries (update as you add implementations)
static const std::vector<std::function<PlanExt(bool, JoinablePlanBuilder::JoinAlgorithm)>> JOB_QUERIES = {
    getIMDbQ1,
    getIMDbQ2,
    getIMDbQ3,
    getIMDbQ4,
    getIMDbQ5,
    getIMDbQ6,
    getIMDbQ7,
    getIMDbQ8,
    getIMDbQ9,
    getIMDbQ10,
    getIMDbQ11,
    getIMDbQ12,
    getIMDbQ13,
    getIMDbQ14,
    getIMDbQ15,
    getIMDbQ16,
    getIMDbQ17,
    getIMDbQ18,
    getIMDbQ19,
    getIMDbQ20
};