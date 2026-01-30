#pragma once
#include "velox/vector/BaseVector.h"
#include "velox/type/Type.h"
#include <vector>
#include <string>
#include <unordered_map>

using namespace facebook::velox;

enum class TpchTable
{
  Region,
  Nation,
  Supplier,
  Customer,
  Orders,
  LineItem,
  Part,
  PartSupp
};

static std::string getTpchTableNames(TpchTable table) {
    switch (table) {
        case TpchTable::Nation:
            return "nation";
        case TpchTable::Region:
            return "region";
        case TpchTable::Customer:
            return "customer";
        case TpchTable::LineItem:
            return "lineitem";
        case TpchTable::Orders:
            return "orders";
        case TpchTable::Part:
            return "part";
        case TpchTable::PartSupp:
            return "partsupp";
        case TpchTable::Supplier:
            return "supplier";
    }
    return ""; // Should never reach here
}

static const std::unordered_map<std::string, TypePtr> kRegionSchema = {
    {"r_regionkey", BIGINT()},
    {"r_name", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kNationSchema = {
    {"n_nationkey", BIGINT()},
    {"n_name", VARCHAR()},
    {"n_regionkey", BIGINT()},
};

static const std::unordered_map<std::string, TypePtr> kSupplierSchema = {
    {"s_suppkey", BIGINT()},
    {"s_name", VARCHAR()},
    {"s_address", VARCHAR()},
    {"s_nationkey", BIGINT()},
    {"s_phone", VARCHAR()},
    {"s_acctbal", DECIMAL(15, 2)},
    {"s_comment", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kCustomerSchema = {
    {"c_custkey", BIGINT()},
    {"c_name", VARCHAR()},
    {"c_address", VARCHAR()},
    {"c_nationkey", BIGINT()},
    {"c_phone", VARCHAR()},
    {"c_acctbal", DECIMAL(15, 2)},
    {"c_mktsegment", VARCHAR()},
    {"c_comment", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kOrdersSchema = {
    {"o_orderkey", BIGINT()},
    {"o_custkey", BIGINT()},
    {"o_orderstatus", VARCHAR()},
    {"o_totalprice", DECIMAL(15, 2)},
    {"o_orderdate", DATE()},
    {"o_orderpriority", VARCHAR()},
    {"o_clerk", VARCHAR()},
    {"o_shippriority", INTEGER()},
    {"o_comment", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kLineItemSchema = {
    {"l_orderkey", BIGINT()},
    {"l_partkey", BIGINT()},
    {"l_suppkey", BIGINT()},
    {"l_linenumber", INTEGER()},
    {"l_quantity", DECIMAL(15, 2)},
    {"l_extendedprice", DECIMAL(15, 2)},
    {"l_discount", DECIMAL(15, 2)},
    {"l_tax", DECIMAL(15, 2)},
    {"l_returnflag", VARCHAR()},
    {"l_linestatus", VARCHAR()},
    {"l_shipdate", DATE()},
    {"l_commitdate", DATE()},
    {"l_receiptdate", DATE()},
    {"l_shipinstruct", VARCHAR()},
    {"l_shipmode", VARCHAR()},
    {"l_comment", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kPartSchema = {
    {"p_partkey", BIGINT()},
    {"p_name", VARCHAR()},
    {"p_mfgr", VARCHAR()},
    {"p_brand", VARCHAR()},
    {"p_type", VARCHAR()},
    {"p_size", INTEGER()},
    {"p_container", VARCHAR()},
    {"p_retailprice", DECIMAL(15, 2)},
    {"p_comment", VARCHAR()},
};

static const std::unordered_map<std::string, TypePtr> kPartSuppSchema = {
    {"ps_partkey", BIGINT()},
    {"ps_suppkey", BIGINT()},
    {"ps_availqty", INTEGER()},
    {"ps_supplycost", DECIMAL(15, 2)},
    {"ps_comment", VARCHAR()},
};

std::shared_ptr<const RowType> getRegionType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getNationType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getSupplierType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCustomerType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getOrdersType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getLineItemType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getPartType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getPartSuppType(const std::vector<std::string>&);