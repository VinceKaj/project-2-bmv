#pragma once
#include <vector>
#include <string>
#include "tpchQueryLibrary.h"
#include "velox/core/PlanNode.h"
#include "velox/exec/PlanNodeStats.h"
#include "velox/exec/Task.h"
#include <sstream>
#include <unordered_map>

std::vector<std::string> serializePlan2(const PlanNodePtr plan, const TaskStats& stats);
std::string serializePlanHeader2();