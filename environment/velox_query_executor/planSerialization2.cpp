#include "planSerialization2.h"


using namespace facebook::velox::core;
using namespace facebook::velox::exec;

struct ParentAndDepth {
    const PlanNode* parent;
    int depth;
};

void dfsJoins(const PlanNode* n, std::vector<const PlanNode*>& out) {
    if (n->is<HashJoinNode>()) 
        out.push_back(n);
    else if (n->is<MergeJoinNode>())
        out.push_back(n);
    for (auto& s : n->sources())
        dfsJoins(s.get(), out);
}

void dfsPD(const PlanNode* n,
                std::unordered_map<PlanNodeId, ParentAndDepth>& pdMap,
            bool root=true) {
    if (!n) return;

    for (const auto& s : n->sources()) {
        const PlanNode* child = s.get();
        dfsPD(child, pdMap, false);

        ParentAndDepth pd{};
        pd.parent = n;
        pd.depth = 0;

        for (const auto& t : s->sources()) {
            if (pdMap.at(t->id()).depth > pd.depth)
                pd.depth = pdMap.at(t->id()).depth;
        }
        pd.depth += 1;
        pdMap.emplace(child->id(), pd);
    }

    if (root) {
        ParentAndDepth pd{};
        pd.parent = nullptr;

        for (const auto& s : n->sources()) {
            if (pdMap.at(s->id()).depth > pd.depth)
                pd.depth = pdMap.at(s->id()).depth;
        }
        pd.depth += 1;

        pdMap.emplace(n->id(), pd);
    }
}


std::string getJoinAlgorithm(const PlanNode* n) {
    if (n->is<HashJoinNode>()) return "HashJoin";
    if (n->is<MergeJoinNode>()) return "MergeJoin";
    if (n->is<NestedLoopJoinNode>()) return "NestedLoopJoin";
    return "Unknown";
}

bool isFilter(const PlanNode* n) {
    return n->as<AbstractJoinNode>()->filter() != nullptr;
}

std::string getJoinType(const PlanNode* n) {
   switch (n->as<AbstractJoinNode>()->joinType()) {
        case JoinType::kInner: return "INNER";
        case JoinType::kLeft:  return "LEFT";
        case JoinType::kRight: return "RIGHT";
        case JoinType::kFull:  return "FULL";
        case JoinType::kLeftSemiFilter:  return "LEFTSEMI";
        case JoinType::kLeftSemiProject:  return "LEFTPROJ";
        case JoinType::kRightSemiFilter:  return "RIGHTSEMI";
        case JoinType::kRightSemiProject:  return "RIGHTPROJ";
        case JoinType::kAnti:  return "ANTI";
        default:               return "UNKNOWN";
    }
    
}

std::string getOutputSchema(const PlanNode* n) {
    auto& outputType = n->outputType();
    std::stringstream ss;
    for (size_t i = 0; i < outputType->size(); i++) {
        if (i > 0) ss << ", ";
        ss << outputType->childAt(i)->toString();
    }
    return ss.str();
}

std::string getOps(const PlanNode* start) {
    if (!start) return "";
    std::stringstream ss;
    const PlanNode* curr = start;
    while (curr) {
        ss << curr->name();
        if (curr->is<AbstractJoinNode>() || curr->sources().size() != 1) {
            break;
        }
        ss << ", ";
        curr = curr->sources()[0].get();
    }
    
    return ss.str();
}

const PlanNode* getLastOps(const PlanNode* start) {
    const PlanNode* curr = start;
    while (curr) {
        if (curr->is<AbstractJoinNode>() || curr->sources().size() != 1) {
            break;
        }
        curr = curr->sources()[0].get();
    }
    return curr;
}

inline bool isMergeAndOrderBy(const PlanNode* node, const PlanNode* child) {
    return node->is<MergeJoinNode>() && child->is<OrderByNode>();
}

std::vector<std::string> serializePlan2(const PlanNodePtr plan, const TaskStats& stats) {
    std::vector<std::string> output;
    auto planStats = toPlanStats(stats);

    std::vector<const PlanNode*> joinNodes;
    dfsJoins(plan.get(), joinNodes);
    
    std::unordered_map<PlanNodeId, ParentAndDepth> pdMap;
    dfsPD(plan.get(), pdMap);

    for (auto* node : joinNodes) {
        std::stringstream ss;

        const ParentAndDepth pd = pdMap.at(node->id());
        const PlanNode* parent =pd.parent;
        const auto* leftChild = node->sources()[0].get();
        const auto* rightChild = node->sources()[1].get();
        
        const auto& nodeStats = planStats.at(node->id());
        const auto& leftOutputStats = planStats.at(node->sources()[0]->id());
        const auto& rightOutputStats = planStats.at(node->sources()[1]->id());
        const auto& leftInputStats = planStats.at(getLastOps(leftChild)->id());
        const auto& rightInputStats = planStats.at(getLastOps(rightChild)->id());

        bool leftStats = isMergeAndOrderBy(node, leftChild); 
        bool rightStats = isMergeAndOrderBy(node, rightChild); 

        ss  << "\t" << getJoinAlgorithm(node)
            << "\t" << getJoinType(node)
            << "\t" << (isFilter(node) ? "1" : "0")
            << "\t" << getOutputSchema(node)
            << "\t" << (parent ? parent->name() : " ")
            << "\t" << getOps(leftChild)
            << "\t" << getOps(rightChild)
            << "\t" << nodeStats.cpuWallTiming.cpuNanos
            << "\t" << nodeStats.cpuWallTiming.wallNanos
            << "\t" << nodeStats.blockedWallNanos
            << "\t" << ( leftStats ? leftOutputStats.cpuWallTiming.cpuNanos : 0)
            << "\t" << ( leftStats ? leftOutputStats.cpuWallTiming.wallNanos : 0)
            << "\t" << ( leftStats ? leftOutputStats.blockedWallNanos : 0)
            << "\t" << ( rightStats ? rightOutputStats.cpuWallTiming.cpuNanos : 0)
            << "\t" << ( rightStats ? rightOutputStats.cpuWallTiming.wallNanos : 0)
            << "\t" << ( rightStats ? rightOutputStats.blockedWallNanos: 0)
            << "\t" << leftOutputStats.outputRows
            << "\t" << leftOutputStats.outputBytes
            << "\t" << leftInputStats.outputRows
            << "\t" << leftInputStats.outputBytes
            << "\t" << rightOutputStats.outputRows
            << "\t" << rightOutputStats.outputBytes
            << "\t" << rightInputStats.outputRows
            << "\t" << rightInputStats.outputBytes
            << "\t" << nodeStats.outputRows
            << "\t" << pd.depth;
        output.push_back(ss.str());
    }
    return output;
}

std::string serializePlanHeader2() {
    std::stringstream ss;
    ss << "\t" << "join_algorithm"
       << "\t" << "join_type"
       << "\t" << "extra_filters"
       << "\t" << "output_schema"
       << "\t" << "parent_ops"
       << "\t" << "left_ops"
       << "\t" << "right_ops"
       << "\t" << "cpu_time"
       << "\t" << "wall_time"
       << "\t" << "blocked_time"
       << "\t" << "left_order_cpu_time"
       << "\t" << "left_order_wall_time"
       << "\t" << "left_order_blocked_time"
       << "\t" << "right_order_cpu_time"
       << "\t" << "right_order_wall_time"
       << "\t" << "right_order_blocked_time"
       << "\t" << "left_output_rows"
       << "\t" << "left_output_data"
       << "\t" << "left_input_rows"
       << "\t" << "left_input_data"
       << "\t" << "right_output_rows"
       << "\t" << "right_output_data"
       << "\t" << "right_input_rows"
       << "\t" << "right_input_data"
       << "\t" << "output_join_rows"
       << "\t" << "depth";
    return ss.str();
}