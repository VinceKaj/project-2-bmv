#pragma once
#include "velox/vector/BaseVector.h"
#include "velox/type/Type.h"
#include <vector>
#include <string>
#include <unordered_map>

using namespace facebook::velox;

enum class IMDbTable
{
  AkaName,
  AkaTitle,
  CastInfo,
  CharName,
  CompCastType,
  CompanyName,
  CompanyType,
  CompleteCast,
  InfoType,
  Keyword,
  KindType,
  LinkType,
  MovieCompanies,
  MovieInfo,
  MovieInfoIdx,
  MovieKeyword,
  MovieLink,
  Name,
  PersonInfo,
  RoleType,
  Title
};

static std::string getIMDbTableNames(IMDbTable table) {
    switch (table) {
        case IMDbTable::AkaName:
            return "aka_name";
        case IMDbTable::AkaTitle:
            return "aka_title";
        case IMDbTable::CastInfo:
            return "cast_info";
        case IMDbTable::CharName:
            return "char_name";
        case IMDbTable::CompCastType:
            return "comp_cast_type";
        case IMDbTable::CompanyName:
            return "company_name";
        case IMDbTable::CompanyType:
            return "company_type";
        case IMDbTable::CompleteCast:
            return "complete_cast";
        case IMDbTable::InfoType:
            return "info_type";
        case IMDbTable::Keyword:
            return "keyword";
        case IMDbTable::KindType:
            return "kind_type";
        case IMDbTable::LinkType:
            return "link_type";
        case IMDbTable::MovieCompanies:
            return "movie_companies";
        case IMDbTable::MovieInfo:
            return "movie_info";
        case IMDbTable::MovieInfoIdx:
            return "movie_info_idx";
        case IMDbTable::MovieKeyword:
            return "movie_keyword";
        case IMDbTable::MovieLink:
            return "movie_link";
        case IMDbTable::Name:
            return "name";
        case IMDbTable::PersonInfo:
            return "person_info";
        case IMDbTable::RoleType:
            return "role_type";
        case IMDbTable::Title:
            return "title";
    }
    return ""; // Should never reach here
}

// Schema definitions for the Join Order Benchmark (JOB) dataset

extern const std::unordered_map<std::string, TypePtr> kAkaNameSchema;
extern const std::unordered_map<std::string, TypePtr> kAkaTitleSchema;
extern const std::unordered_map<std::string, TypePtr> kCastInfoSchema;
extern const std::unordered_map<std::string, TypePtr> kCharNameSchema;
extern const std::unordered_map<std::string, TypePtr> kCompCastTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kCompanyNameSchema;
extern const std::unordered_map<std::string, TypePtr> kCompanyTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kCompleteCastSchema;
extern const std::unordered_map<std::string, TypePtr> kInfoTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kKeywordSchema;
extern const std::unordered_map<std::string, TypePtr> kKindTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kLinkTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kMovieCompaniesSchema;
extern const std::unordered_map<std::string, TypePtr> kMovieInfoSchema;
extern const std::unordered_map<std::string, TypePtr> kMovieInfoIdxSchema;
extern const std::unordered_map<std::string, TypePtr> kMovieKeywordSchema;
extern const std::unordered_map<std::string, TypePtr> kMovieLinkSchema;
extern const std::unordered_map<std::string, TypePtr> kNameSchema;
extern const std::unordered_map<std::string, TypePtr> kPersonInfoSchema;
extern const std::unordered_map<std::string, TypePtr> kRoleTypeSchema;
extern const std::unordered_map<std::string, TypePtr> kTitleSchema;

// Accessor function declarations
std::shared_ptr<const RowType> getAkaNameType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getAkaTitleType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCastInfoType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCharNameType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCompCastTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCompanyNameType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCompanyTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getCompleteCastType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getInfoTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getKeywordType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getKindTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getLinkTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getMovieCompaniesType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getMovieInfoType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getMovieInfoIdxType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getMovieKeywordType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getMovieLinkType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getNameType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getPersonInfoType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getRoleTypeType(const std::vector<std::string>&);
std::shared_ptr<const RowType> getTitleType(const std::vector<std::string>&);
