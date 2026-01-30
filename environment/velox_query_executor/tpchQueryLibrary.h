#pragma once
#include <string>
#include <vector>
#include "velox/vector/BaseVector.h"
#include "velox/exec/tests/utils/PlanBuilder.h"
#include "JoinablePlanBuilder.h"
#include "tpchTableSchema.h"

using namespace facebook::velox::core;
using namespace facebook::velox::exec::test;

PlanExt getMyQ2(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ3(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ4(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ5(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ7(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ8(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ9(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ10(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ11(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ12(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ13(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ14(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ15(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ16(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ17(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ18(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ19(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ20(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ21(bool, JoinablePlanBuilder::JoinAlgorithm);
PlanExt getMyQ22(bool, JoinablePlanBuilder::JoinAlgorithm);


static const std::vector<std::function<PlanExt(bool, JoinablePlanBuilder::JoinAlgorithm)>> QUERIES = {
    getMyQ2,
    getMyQ3,
    getMyQ4,
    getMyQ5,
    // getMyQ7, // broken for some reason
    getMyQ8,
    getMyQ9,
    getMyQ10,
    getMyQ11,
    getMyQ12,
    getMyQ13,
    getMyQ14,
    getMyQ15,
    getMyQ16,
    getMyQ17,
    getMyQ18,
    getMyQ19,
    getMyQ20,
    getMyQ21,
    getMyQ22,
};

std::vector<std::string> mergeColumnNames(
    const std::vector<std::string> &,
    const std::vector<std::string> &);

std::string formatDateFilter(
    const std::string &stringDate,
    const RowTypePtr &rowType,
    const std::string &lowerBound,
    const std::string &upperBound);
