#include "tpchTableSchema.h"

using namespace facebook::velox;

std::shared_ptr<const RowType> buildRowFromSelected(
    std::vector<std::string> selectedColumns,
    const std::unordered_map<std::string, TypePtr> &schema)
{

  std::vector<TypePtr> types;
  types.reserve(selectedColumns.size());

  for (const auto &name : selectedColumns)
  {
    auto it = schema.find(name);
    types.emplace_back(it->second);
  }

  return std::make_shared<RowType>(std::move(selectedColumns), std::move(types));
}

// Funkcje zwracające wybrane kolumny

std::shared_ptr<const RowType> getRegionType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kRegionSchema);
}

std::shared_ptr<const RowType> getNationType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kNationSchema);
}

std::shared_ptr<const RowType> getSupplierType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kSupplierSchema);
}

std::shared_ptr<const RowType> getCustomerType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kCustomerSchema);
}

std::shared_ptr<const RowType> getOrdersType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kOrdersSchema);
}

std::shared_ptr<const RowType> getLineItemType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kLineItemSchema);
}

std::shared_ptr<const RowType> getPartType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kPartSchema);
}

std::shared_ptr<const RowType> getPartSuppType(const std::vector<std::string> &selectedColumns)
{
  return buildRowFromSelected(selectedColumns, kPartSuppSchema);
}