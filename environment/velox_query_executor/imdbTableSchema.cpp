#include "imdbTableSchema.h"

using namespace facebook::velox;

// --- Helper for building RowType ---
static std::shared_ptr<const RowType> buildRowFromSelected(
    std::vector<std::string> selectedColumns,
    const std::unordered_map<std::string, TypePtr> &schema)
{
    std::vector<TypePtr> types;
    types.reserve(selectedColumns.size());

    for (const auto &name : selectedColumns)
    {
        auto it = schema.find(name);
        if (it == schema.end()) {
             VELOX_FAIL("Column name not found in schema: {}", name);
        }
        types.emplace_back(it->second);
    }

    return std::make_shared<RowType>(std::move(selectedColumns), std::move(types));
}

// --- Schema Definitions (Standard JOB Schema) ---
// Note: In a real project, these might be declared in the .h and defined here.

const std::unordered_map<std::string, TypePtr> kAkaNameSchema = {
    {"id", INTEGER()}, {"person_id", INTEGER()}, {"name", VARCHAR()},
    {"imdb_index", VARCHAR()}, {"name_pcode_cf", VARCHAR()},
    {"name_pcode_nf", VARCHAR()}, {"surname_pcode", VARCHAR()}, {"md5sum", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kAkaTitleSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"title", VARCHAR()},
    {"imdb_index", VARCHAR()}, {"kind_id", INTEGER()}, {"production_year", INTEGER()},
    {"phonetic_code", VARCHAR()}, {"episode_of_id", INTEGER()}, {"season_nr", INTEGER()},
    {"episode_nr", INTEGER()}, {"note", VARCHAR()}, {"md5sum", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kCastInfoSchema = {
    {"id", INTEGER()}, {"person_id", INTEGER()}, {"movie_id", INTEGER()},
    {"person_role_id", INTEGER()}, {"note", VARCHAR()}, {"nr_order", INTEGER()},
    {"role_id", INTEGER()}};

const std::unordered_map<std::string, TypePtr> kCharNameSchema = {
    {"id", INTEGER()}, {"name", VARCHAR()}, {"imdb_index", VARCHAR()},
    {"imdb_id", INTEGER()}, {"name_pcode_cf", VARCHAR()},
    {"name_pcode_nf", VARCHAR()}, {"surname_pcode", VARCHAR()}, {"md5sum", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kCompCastTypeSchema = {
    {"id", INTEGER()}, {"kind", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kCompanyNameSchema = {
    {"id", INTEGER()}, {"name", VARCHAR()}, {"country_code", VARCHAR()},
    {"imdb_id", INTEGER()}, {"name_pcode_nf", VARCHAR()},
    {"name_pcode_sf", VARCHAR()}, {"md5sum", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kCompanyTypeSchema = {
    {"id", INTEGER()}, {"kind", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kCompleteCastSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"subject_id", INTEGER()},
    {"status_id", INTEGER()}};

const std::unordered_map<std::string, TypePtr> kInfoTypeSchema = {
    {"id", INTEGER()}, {"info", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kKeywordSchema = {
    {"id", INTEGER()}, {"keyword", VARCHAR()}, {"phonetic_code", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kKindTypeSchema = {
    {"id", INTEGER()}, {"kind", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kLinkTypeSchema = {
    {"id", INTEGER()}, {"link", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kMovieCompaniesSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"company_id", INTEGER()},
    {"company_type_id", INTEGER()}, {"note", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kMovieInfoSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"info_type_id", INTEGER()},
    {"info", VARCHAR()}, {"note", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kMovieInfoIdxSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"info_type_id", INTEGER()},
    {"info", VARCHAR()}, {"note", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kMovieKeywordSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"keyword_id", INTEGER()}};

const std::unordered_map<std::string, TypePtr> kMovieLinkSchema = {
    {"id", INTEGER()}, {"movie_id", INTEGER()}, {"linked_movie_id", INTEGER()},
    {"link_type_id", INTEGER()}};

const std::unordered_map<std::string, TypePtr> kNameSchema = {
    {"id", INTEGER()}, {"name", VARCHAR()}, {"imdb_index", VARCHAR()},
    {"imdb_id", INTEGER()}, {"gender", VARCHAR()}, {"name_pcode_cf", VARCHAR()},
    {"name_pcode_nf", VARCHAR()}, {"surname_pcode", VARCHAR()}, {"md5sum", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kPersonInfoSchema = {
    {"id", INTEGER()}, {"person_id", INTEGER()}, {"info_type_id", INTEGER()},
    {"info", VARCHAR()}, {"note", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kRoleTypeSchema = {
    {"id", INTEGER()}, {"role", VARCHAR()}};

const std::unordered_map<std::string, TypePtr> kTitleSchema = {
    {"id", INTEGER()}, {"title", VARCHAR()}, {"imdb_index", VARCHAR()},
    {"kind_id", INTEGER()}, {"production_year", INTEGER()}, {"imdb_id", INTEGER()},
    {"phonetic_code", VARCHAR()}, {"episode_of_id", INTEGER()}, {"season_nr", INTEGER()},
    {"episode_nr", INTEGER()}, {"series_years", VARCHAR()}, {"md5sum", VARCHAR()}};


// --- Accessor Functions ---

std::shared_ptr<const RowType> getAkaNameType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kAkaNameSchema);
}

std::shared_ptr<const RowType> getAkaTitleType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kAkaTitleSchema);
}

std::shared_ptr<const RowType> getCastInfoType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCastInfoSchema);
}

std::shared_ptr<const RowType> getCharNameType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCharNameSchema);
}

std::shared_ptr<const RowType> getCompCastTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCompCastTypeSchema);
}

std::shared_ptr<const RowType> getCompanyNameType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCompanyNameSchema);
}

std::shared_ptr<const RowType> getCompanyTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCompanyTypeSchema);
}

std::shared_ptr<const RowType> getCompleteCastType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kCompleteCastSchema);
}

std::shared_ptr<const RowType> getInfoTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kInfoTypeSchema);
}

std::shared_ptr<const RowType> getKeywordType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kKeywordSchema);
}

std::shared_ptr<const RowType> getKindTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kKindTypeSchema);
}

std::shared_ptr<const RowType> getLinkTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kLinkTypeSchema);
}

std::shared_ptr<const RowType> getMovieCompaniesType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kMovieCompaniesSchema);
}

std::shared_ptr<const RowType> getMovieInfoType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kMovieInfoSchema);
}

std::shared_ptr<const RowType> getMovieInfoIdxType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kMovieInfoIdxSchema);
}

std::shared_ptr<const RowType> getMovieKeywordType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kMovieKeywordSchema);
}

std::shared_ptr<const RowType> getMovieLinkType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kMovieLinkSchema);
}

std::shared_ptr<const RowType> getNameType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kNameSchema);
}

std::shared_ptr<const RowType> getPersonInfoType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kPersonInfoSchema);
}

std::shared_ptr<const RowType> getRoleTypeType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kRoleTypeSchema);
}

std::shared_ptr<const RowType> getTitleType(const std::vector<std::string> &selectedColumns)
{
    return buildRowFromSelected(selectedColumns, kTitleSchema);
}