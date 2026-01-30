#include "joinOrderLibrary.h"


PlanExt getIMDbQ1(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> charNameColumns = {"id", "name"};
    std::vector<std::string> castInfoColumns = {
        "person_role_id", "movie_id", "role_id", "note"};
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> roleTypeColumns = {"id", "role"};
    std::vector<std::string> titleColumns = {
        "id", "title", "production_year"};

    // 2. Get Row Types (Inferring helper functions exist)
    auto charNameType = getCharNameType(charNameColumns);
    auto castInfoType = getCastInfoType(castInfoColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto roleTypeType = getRoleTypeType(roleTypeColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId charNameScanId;
    PlanNodeId castInfoScanId;
    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId roleTypeScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes ---

    // RoleType: Filter role = 'actor'
    auto roleTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(roleTypeType)
        .filter("role = 'actor'")
        .captureScanNodeId(roleTypeScanId)
        .planNode();
    planExt.scans.emplace_back(roleTypeScanId, IMDbTable::RoleType);

    // CharName: No filter
    auto charNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(charNameType)
        .captureScanNodeId(charNameScanId)
        .planNode();
    planExt.scans.emplace_back(charNameScanId, IMDbTable::CharName);

    // Title: Filter production_year > 2005
    auto titleNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 2005")
        .captureScanNodeId(titleScanId)
        .planNode();
    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);

    // CompanyName: Filter country_code = '[ru]'
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[ru]'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    // CompanyType: No filter (joined on id)
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    // --- Build Sub-Branches ---

    // Companies Branch: MovieCompanies ⋈ CompanyName ⋈ CompanyType
    // This allows us to filter down to "Russian companies" before joining the main movie list
    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "company_type_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id"}, // Only movie_id needed to join back to main chain
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---

    // Start with CastInfo (highly selective filter)
    // Chain: CastInfo -> RoleType -> CharName -> Title -> CompaniesBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(castInfoType)
        .filter("note LIKE '%(voice)%'")
        .filter("note LIKE '%(uncredited)%'")
        .captureScanNodeId(castInfoScanId)
        // Join RoleType
        .joinSelector(
            algorithm,
            {"role_id"},
            {"id"},
            roleTypeNode,
            "",
            {"person_role_id", "movie_id"}, // Keep IDs for next joins
            core::JoinType::kInner)
        // Join CharName
        .joinSelector(
            algorithm,
            {"person_role_id"},
            {"id"},
            charNameNode,
            "",
            {"name", "movie_id"}, // Keep name for result, movie_id for next joins
            core::JoinType::kInner)
        // Join Title
        .joinSelector(
            algorithm,
            {"movie_id"},
            {"id"},
            titleNode,
            "",
            {"name", "title", "movie_id"}, // Keep title, need movie_id for companies
            core::JoinType::kInner)
        // Join Companies Branch
        .joinSelector(
            algorithm,
            {"movie_id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"name", "title"}, // All joins done, keep projection cols
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS uncredited_voiced_character", 
             "min(title) AS russian_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(castInfoScanId, IMDbTable::CastInfo);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ2(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> charNameColumns = {"id", "name"};
    std::vector<std::string> castInfoColumns = {
        "person_role_id", "movie_id", "role_id", "note"};
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> roleTypeColumns = {"id", "role"};
    std::vector<std::string> titleColumns = {
        "id", "title", "production_year"};

    // 2. Get Row Types
    auto charNameType = getCharNameType(charNameColumns);
    auto castInfoType = getCastInfoType(castInfoColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto roleTypeType = getRoleTypeType(roleTypeColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId charNameScanId;
    PlanNodeId castInfoScanId;
    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId roleTypeScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes ---

    // RoleType: Filter role = 'actor'
    auto roleTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(roleTypeType)
        .filter("role = 'actor'")
        .captureScanNodeId(roleTypeScanId)
        .planNode();
    planExt.scans.emplace_back(roleTypeScanId, IMDbTable::RoleType);

    // CharName: No filter
    auto charNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(charNameType)
        .captureScanNodeId(charNameScanId)
        .planNode();
    planExt.scans.emplace_back(charNameScanId, IMDbTable::CharName);

    // CompanyName: Filter country_code = '[ru]'
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[ru]'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    // CompanyType: No filter
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    // --- Build Sub-Branches ---

    // 1. Companies Branch: MovieCompanies ⋈ CompanyName ⋈ CompanyType
    // Returns distinct movie_ids associated with Russian companies
    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "company_type_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id"}, // Only need movie_id to join back to Title
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // 2. Cast Branch: CastInfo ⋈ RoleType ⋈ CharName
    // Filters for 'actor' role but with '(producer)' note, gets character names
    auto castBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(castInfoType)
        .filter("note LIKE '%(producer)%'")
        .captureScanNodeId(castInfoScanId)
        .joinSelector(
            algorithm,
            {"role_id"},
            {"id"},
            roleTypeNode,
            "",
            {"person_role_id", "movie_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"person_role_id"},
            {"id"},
            charNameNode,
            "",
            {"name", "movie_id"}, // Need name for projection, movie_id for join
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(castInfoScanId, IMDbTable::CastInfo);

    // --- Main Pipeline ---

    // Title (filtered > 2010) ⋈ CompaniesBranch ⋈ CastBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 2010")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"id", "title"}, // Keep ID for next join, Title for result
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            castBranch,
            "",
            {"name", "title"}, // Ready for aggregation
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS character", 
             "min(title) AS russian_mov_with_actor_producer"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ3(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> charNameColumns = {"id", "name"};
    std::vector<std::string> castInfoColumns = {
        "person_role_id", "movie_id", "role_id", "note"};
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> roleTypeColumns = {"id"};
    std::vector<std::string> titleColumns = {
        "id", "title", "production_year"};

    // 2. Get Row Types
    auto charNameType = getCharNameType(charNameColumns);
    auto castInfoType = getCastInfoType(castInfoColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto roleTypeType = getRoleTypeType(roleTypeColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId charNameScanId;
    PlanNodeId castInfoScanId;
    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId roleTypeScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes ---

    // RoleType: No string filter specified in SQL, just a join key
    auto roleTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(roleTypeType)
        .captureScanNodeId(roleTypeScanId)
        .planNode();
    planExt.scans.emplace_back(roleTypeScanId, IMDbTable::RoleType);

    // CharName: No filter
    auto charNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(charNameType)
        .captureScanNodeId(charNameScanId)
        .planNode();
    planExt.scans.emplace_back(charNameScanId, IMDbTable::CharName);

    // CompanyName: Filter country_code = '[us]'
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    // CompanyType: No filter
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    // --- Build Sub-Branches ---

    // 1. Companies Branch: MovieCompanies ⋈ CompanyName ⋈ CompanyType
    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "company_type_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id"}, // Only need movie_id to join back to Title
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // 2. Cast Branch: CastInfo ⋈ RoleType ⋈ CharName
    auto castBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(castInfoType)
        .filter("note LIKE '%(producer)%'")
        .captureScanNodeId(castInfoScanId)
        .joinSelector(
            algorithm,
            {"role_id"},
            {"id"},
            roleTypeNode,
            "",
            {"person_role_id", "movie_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"person_role_id"},
            {"id"},
            charNameNode,
            "",
            {"name", "movie_id"}, // Need name for projection, movie_id for join
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(castInfoScanId, IMDbTable::CastInfo);

    // --- Main Pipeline ---

    // Title (filtered > 1990) ⋈ CompaniesBranch ⋈ CastBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 1990")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"id", "title"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            castBranch,
            "",
            {"name", "title"},
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS character", 
             "min(title) AS movie_with_american_producer"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ4(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> linkTypeColumns = {"id", "link"};
    std::vector<std::string> movieCompaniesColumns = {"movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> movieLinkColumns = {"movie_id", "link_type_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto linkTypeType = getLinkTypeType(linkTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto movieLinkType = getMovieLinkType(movieLinkColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId keywordScanId;
    PlanNodeId linkTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId movieKeywordScanId;
    PlanNodeId movieLinkScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes & Small Branches ---

    // 1. Keyword Branch: Keyword(sequel) ⋈ MovieKeyword
    // Result: movie_id
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter("keyword = 'sequel'")
        .captureScanNodeId(keywordScanId)
        .planNode();
    planExt.scans.emplace_back(keywordScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(movieKeywordScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Keep only movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieKeywordScanId, IMDbTable::MovieKeyword);

    // 2. Link Branch: LinkType(follow) ⋈ MovieLink
    // Result: movie_id, link
    auto linkTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(linkTypeType)
        .filter("link LIKE '%follow%'")
        .captureScanNodeId(linkTypeScanId)
        .planNode();
    planExt.scans.emplace_back(linkTypeScanId, IMDbTable::LinkType);

    auto linkBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieLinkType)
        .captureScanNodeId(movieLinkScanId)
        .joinSelector(
            algorithm,
            {"link_type_id"},
            {"id"},
            linkTypeNode,
            "",
            {"movie_id", "link"}, // Keep movie_id for join, link for result
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieLinkScanId, IMDbTable::MovieLink);

    // 3. Company Branch: MovieCompanies(null note) ⋈ CompanyType(prod) ⋈ CompanyName(non-PL/filtered)
    // Result: movie_id, name
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code != '[pl]'")
        .filter("name LIKE '%Film%' OR name LIKE '%Warner%'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    auto companyBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note IS NULL")
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, // Keep movie_id for join, name for result
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---

    // Title(1950-2000) ⋈ KeywordBranch ⋈ LinkBranch ⋈ CompanyBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year BETWEEN 1950 AND 2000")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, // Join successful, keep title
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            linkBranch,
            "",
            {"id", "title", "link"}, // Collect link column
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companyBranch,
            "",
            {"name", "link", "title"}, // Collect name column
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS from_company", 
             "min(link) AS movie_link_type",
             "min(title) AS non_polish_sequel_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ5(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> linkTypeColumns = {"id", "link"};
    std::vector<std::string> movieCompaniesColumns = {"movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> movieLinkColumns = {"movie_id", "link_type_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto linkTypeType = getLinkTypeType(linkTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto movieLinkType = getMovieLinkType(movieLinkColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId keywordScanId;
    PlanNodeId linkTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId movieKeywordScanId;
    PlanNodeId movieLinkScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes & Small Branches ---

    // 1. Keyword Branch: Keyword(sequel) ⋈ MovieKeyword
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter("keyword = 'sequel'")
        .captureScanNodeId(keywordScanId)
        .planNode();
    planExt.scans.emplace_back(keywordScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(movieKeywordScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Keep only movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieKeywordScanId, IMDbTable::MovieKeyword);

    // 2. Link Branch: LinkType(follows) ⋈ MovieLink
    auto linkTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(linkTypeType)
        .filter("link LIKE '%follows%'")
        .captureScanNodeId(linkTypeScanId)
        .planNode();
    planExt.scans.emplace_back(linkTypeScanId, IMDbTable::LinkType);

    auto linkBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieLinkType)
        .captureScanNodeId(movieLinkScanId)
        .joinSelector(
            algorithm,
            {"link_type_id"},
            {"id"},
            linkTypeNode,
            "",
            {"movie_id", "link"}, // Keep movie_id for join, link for result
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieLinkScanId, IMDbTable::MovieLink);

    // 3. Company Branch: MovieCompanies(null note) ⋈ CompanyType(prod) ⋈ CompanyName(non-PL/filtered)
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code != '[pl]'")
        .filter("name LIKE '%Film%' OR name LIKE '%Warner%'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    auto companyBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note IS NULL")
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, // Keep movie_id for join, name for result
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---

    // Title(1998, 'Money') ⋈ KeywordBranch ⋈ LinkBranch ⋈ CompanyBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year = 1998")
        .filter("title LIKE '%Money%'")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, // Join successful, keep title
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            linkBranch,
            "",
            {"id", "title", "link"}, // Collect link column
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companyBranch,
            "",
            {"name", "link", "title"}, // Collect name column
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS from_company", 
             "min(link) AS movie_link_type",
             "min(title) AS sequel_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ6(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> linkTypeColumns = {"id", "link"};
    std::vector<std::string> movieCompaniesColumns = {"movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> movieLinkColumns = {"movie_id", "link_type_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto linkTypeType = getLinkTypeType(linkTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto movieLinkType = getMovieLinkType(movieLinkColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId keywordScanId;
    PlanNodeId linkTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId movieKeywordScanId;
    PlanNodeId movieLinkScanId;
    PlanNodeId titleScanId;

    // --- Build Leaf Nodes & Small Branches ---

    // 1. Keyword Branch: Keyword(sequel) ⋈ MovieKeyword
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter("keyword = 'sequel'")
        .captureScanNodeId(keywordScanId)
        .planNode();
    planExt.scans.emplace_back(keywordScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(movieKeywordScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Keep only movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieKeywordScanId, IMDbTable::MovieKeyword);

    // 2. Link Branch: LinkType(follow) ⋈ MovieLink
    auto linkTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(linkTypeType)
        .filter("link LIKE '%follow%'")
        .captureScanNodeId(linkTypeScanId)
        .planNode();
    planExt.scans.emplace_back(linkTypeScanId, IMDbTable::LinkType);

    auto linkBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieLinkType)
        .captureScanNodeId(movieLinkScanId)
        .joinSelector(
            algorithm,
            {"link_type_id"},
            {"id"},
            linkTypeNode,
            "",
            {"movie_id", "link"}, // Keep movie_id for join, link for result
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieLinkScanId, IMDbTable::MovieLink);

    // 3. Company Branch: MovieCompanies(null note) ⋈ CompanyType(prod) ⋈ CompanyName(US)
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    auto companyBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note IS NULL")
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, // Keep movie_id for join (name not needed for min(title) only query, but good to keep if needed)
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---

    // Title(>1990) ⋈ KeywordBranch ⋈ LinkBranch ⋈ CompanyBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 1990")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            linkBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companyBranch,
            "",
            {"title"}, // Final projection columns
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(title) AS movie_title"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ7(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> linkTypeColumns = {"id", "link"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> movieLinkColumns = {"movie_id", "link_type_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto linkTypeType = getLinkTypeType(linkTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto movieLinkType = getMovieLinkType(movieLinkColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId companyNameScanId;
    PlanNodeId companyTypeScanId;
    PlanNodeId keywordScanId;
    PlanNodeId linkTypeScanId;
    PlanNodeId movieCompaniesScanId;
    PlanNodeId movieKeywordScanId;
    PlanNodeId movieLinkScanId;
    PlanNodeId titleScanId;

    // --- Build Branches ---

    // 1. Keyword Branch: Keyword(IN clause) ⋈ MovieKeyword
    // Filter: k.keyword IN ('sequel', 'revenge', 'based-on-novel')
    // Rewritten as OR chain to avoid "complex literal" allocator issues
    std::string keywordFilter = 
        "keyword = 'sequel' OR keyword = 'revenge' OR keyword = 'based-on-novel'";

    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter(keywordFilter)
        .captureScanNodeId(keywordScanId)
        .planNode();
    planExt.scans.emplace_back(keywordScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(movieKeywordScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Only movie_id needed
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieKeywordScanId, IMDbTable::MovieKeyword);

    // 2. Link Branch: LinkType ⋈ MovieLink
    // Note: SQL shows no specific filter on link_type columns, just the join existence.
    auto linkTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(linkTypeType)
        .captureScanNodeId(linkTypeScanId)
        .planNode();
    planExt.scans.emplace_back(linkTypeScanId, IMDbTable::LinkType);

    auto linkBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieLinkType)
        .captureScanNodeId(movieLinkScanId)
        .joinSelector(
            algorithm,
            {"link_type_id"},
            {"id"},
            linkTypeNode,
            "",
            {"movie_id"}, // Only movie_id needed
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieLinkScanId, IMDbTable::MovieLink);

    // 3. Company Branch: 
    //    MovieCompanies(note IS NOT NULL) 
    //    ⋈ CompanyType(kind != 'production companies') 
    //    ⋈ CompanyName(country_code != '[pl]')
    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code != '[pl]'")
        .captureScanNodeId(companyNameScanId)
        .planNode();
    planExt.scans.emplace_back(companyNameScanId, IMDbTable::CompanyName);

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind != 'production companies'")
        .filter("kind IS NOT NULL")
        .captureScanNodeId(companyTypeScanId)
        .planNode();
    planExt.scans.emplace_back(companyTypeScanId, IMDbTable::CompanyType);

    auto companyBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note IS NOT NULL")
        .captureScanNodeId(movieCompaniesScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id", "note"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "note", "name"}, // Keep note and name for projection
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(movieCompaniesScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---

    // Title(>1950) ⋈ KeywordBranch ⋈ LinkBranch ⋈ CompanyBranch
    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 1950")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            linkBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companyBranch,
            "",
            {"name", "note", "title"}, // Final columns for aggregation
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS from_company", 
             "min(note) AS production_note",
             "min(title) AS movie_based_on_book"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ8(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Genre Info (MovieInfo ⋈ InfoType) ---
    // Filter: it1.info = 'genres' AND mi.info IN ('Drama', 'Horror')
    
    auto infoTypeGenres = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'genres'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter("info = 'Drama' OR info = 'Horror'")
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS genre", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeGenres,
            "",
            {"movie_id", "genre"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Rating Info (MovieInfoIdx ⋈ InfoType) ---
    // Filter: it2.info = 'rating' AND mi_idx.info > '8.0'

    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .filter("info > '8.0'")
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: ct.kind = 'production companies' AND cn.country_code = '[us]'

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, 
            core::JoinType::kInner)
        // FIX: Rename 'name' to 'company_name' to avoid collision with any potential 'name' columns
        .project({"movie_id", "name AS company_name"})
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(2005-2008) ⋈ GenreBranch ⋈ RatingBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year BETWEEN 2005 AND 2008")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"id", "title", "rating"}, // Select the renamed 'rating' column
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"company_name", "rating", "title"}, // Select the renamed 'company_name' column
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(company_name) AS movie_company", 
             "min(rating) AS rating",
             "min(title) AS drama_horror_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ9(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Budget Info (MovieInfo ⋈ InfoType='budget') ---
    auto infoTypeBudget = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'budget'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS budget", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeBudget,
            "",
            {"movie_id", "budget"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Rank Info (MovieInfoIdx ⋈ InfoType='bottom 10 rank') ---
    auto infoTypeRank = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'bottom 10 rank'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .captureScanNodeId(miIdxScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRank,
            "",
            {"movie_id"}, // Only movie_id needed for join existence
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: ct.kind IN ('production companies', 'distributors') AND ct.kind IS NOT NULL
    // Filter: cn.country_code = '[us]'

    std::string companyTypeFilter = 
        "(kind = 'production companies' OR kind = 'distributors') AND kind IS NOT NULL";

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter(companyTypeFilter)
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, // Only movie_id needed
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(>2000, specific titles) ⋈ BudgetBranch ⋈ RankBranch ⋈ CompaniesBranch

    std::string titleFilter = 
        "(title LIKE 'Birdemic%' OR title LIKE '%Movie%') AND production_year > 2000";

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter(titleFilter)
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title", "budget"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"id", "title", "budget"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"budget", "title"}, // Final columns for aggregation
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(budget) AS budget", 
             "min(title) AS unsuccsessful_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ10(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Genre Info (MovieInfo ⋈ InfoType) ---
    // Filter: it1.info = 'genres'
    // Filter: mi.info IN ('Drama', 'Horror', 'Western', 'Family')
    // Rewritten as OR chain to avoid allocator issues with complex literals
    std::string genreFilter = 
        "info = 'Drama' OR info = 'Horror' OR info = 'Western' OR info = 'Family'";

    auto infoTypeGenres = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'genres'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter(genreFilter)
        .captureScanNodeId(miScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeGenres,
            "",
            {"movie_id"}, // Only need movie_id to join main branch
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Rating Info (MovieInfoIdx ⋈ InfoType) ---
    // Filter: it2.info = 'rating' AND mi_idx.info > '7.0'

    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .filter("info > '7.0'")
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: ct.kind = 'production companies' AND cn.country_code = '[us]'

    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, // Keep name for final projection
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(2000-2010) ⋈ GenreBranch ⋈ RatingBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year BETWEEN 2000 AND 2010")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"id", "title", "rating"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"name", "rating", "title"},
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS movie_company", 
             "min(rating) AS rating",
             "min(title) AS mainstream_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ11(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"};
    std::vector<std::string> titleColumns = {"id", "title", "kind_id"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId, ktScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id", "release_date"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: ct.kind = 'production companies' AND cn.country_code = '[de]'
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[de]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, // Only need movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title ⋈ KindBranch ⋈ ReleaseBranch ⋈ RatingBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"}, // Renamed id to title_id to avoid collision
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title", "release_date"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"title_id", "title", "release_date", "rating"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"title", "release_date", "rating"},
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(release_date) AS release_date", 
             "min(rating) AS rating",
             "min(title) AS german_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ12(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"}; // release dates
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"}; // ratings
    std::vector<std::string> titleColumns = {"id", "title", "kind_id"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId, ktScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Note: We do NOT need the actual release date string in the output, just the existence of the row.
    // So we project only movie_id to avoid "info" column collision with ratings.
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .captureScanNodeId(miScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id"}, // DROP "info" here to avoid collision
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // We NEED the "info" column here for the MIN(rating) aggregation.
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: US production companies
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, // Keep name for output
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title ⋈ KindBranch ⋈ ReleaseBranch ⋈ RatingBranch ⋈ CompaniesBranch

    std::string titleFilter = 
        "title != '' AND (title LIKE '%Champion%' OR title LIKE '%Loser%')";

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter(titleFilter)
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"},
            core::JoinType::kInner)
        // Join Release Dates (no "info" column here, strictly filtering)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title"}, 
            core::JoinType::kInner)
        // Join Ratings (adds "rating" column)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"title_id", "title", "rating"}, 
            core::JoinType::kInner)
        // Join Companies (adds "name" column)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"name", "rating", "title"}, 
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS producing_company", 
             "min(rating) AS rating", 
             "min(title) AS movie_about_winning"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ13(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"}; // release dates
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"}; // ratings
    std::vector<std::string> titleColumns = {"id", "title", "kind_id"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId, ktScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Project only movie_id to avoid "info" column collision
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // Project movie_id and info (rating)
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: US production companies
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Filter: title != '' AND (title LIKE 'Champion%' OR title LIKE 'Loser%')
    std::string titleFilter = 
        "title != '' AND (title LIKE 'Champion%' OR title LIKE 'Loser%')";

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter(titleFilter)
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"title_id", "title", "rating"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"name", "rating", "title"}, 
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS producing_company", 
             "min(rating) AS rating", 
             "min(title) AS movie_about_winning"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ14(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> companyNameColumns = {"id", "name", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id", "kind"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info"}; // release dates
    std::vector<std::string> movieInfoIdxColumns = {
        "movie_id", "info_type_id", "info"}; // ratings
    std::vector<std::string> titleColumns = {"id", "title", "kind_id"};

    // 2. Get Row Types
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId cnScanId, ctScanId, it1ScanId, it2ScanId, ktScanId;
    PlanNodeId mcScanId, miScanId, miIdxScanId, titleScanId;

    // --- Branch 1: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Project only movie_id (existence check), ignoring the actual date string
    // to avoid collision with rating "info".
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 2: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // Keep "info" (rating value)
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 3: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: US production companies
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .filter("kind = 'production companies'")
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id", "name"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title(kind='movie') ⋈ ReleaseBranch ⋈ RatingBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"title_id", "title", "rating"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"name", "rating", "title"}, 
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(name) AS producing_company", 
             "min(rating) AS rating", 
             "min(title) AS movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ15(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieInfoColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year", "kind_id"};

    // 2. Get Row Types
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId it1ScanId, it2ScanId, kScanId, ktScanId;
    PlanNodeId miScanId, miIdxScanId, mkScanId, titleScanId;

    // --- Branch 1: Keywords (Keyword ⋈ MovieKeyword) ---
    // Filter: k.keyword IN ('murder', 'murder-in-title', 'blood', 'violence')
    std::string keywordFilter = 
        "keyword = 'murder' OR keyword = 'murder-in-title' OR keyword = 'blood' OR keyword = 'violence'";

    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter(keywordFilter)
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Only need movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 2: Countries (MovieInfo ⋈ InfoType='countries') ---
    // Filter: mi.info IN ('Sweden', 'Norway', 'Germany', 'Denmark', 'Swedish', 'Denish', 'Norwegian', 'German', 'USA', 'American')
    std::string countryFilter = 
        "info = 'Sweden' OR info = 'Norway' OR info = 'Germany' OR info = 'Denmark' OR "
        "info = 'Swedish' OR info = 'Denish' OR info = 'Norwegian' OR info = 'German' OR "
        "info = 'USA' OR info = 'American'";

    auto infoTypeCountry = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'countries'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter(countryFilter)
        .captureScanNodeId(miScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeCountry,
            "",
            {"movie_id"}, // Only movie_id needed for existence check
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 3: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // Filter: mi_idx.info < '8.5'
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .filter("info < '8.5'")
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title(>2010, kind='movie') ⋈ KeywordBranch ⋈ CountryBranch ⋈ RatingBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 2010")
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"title_id", "title"}, // Filter by keyword existence
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title"}, // Filter by country existence
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"rating", "title"}, // Add rating info
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(rating) AS rating", 
             "min(title) AS northern_dark_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ16(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieInfoColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year", "kind_id"};

    // 2. Get Row Types
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId it1ScanId, it2ScanId, kScanId, ktScanId;
    PlanNodeId miScanId, miIdxScanId, mkScanId, titleScanId;

    // --- Branch 1: Keywords (Keyword ⋈ MovieKeyword) ---
    // Filter: k.keyword IN ('murder', 'murder-in-title')
    std::string keywordFilter = "keyword = 'murder' OR keyword = 'murder-in-title'";

    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter(keywordFilter)
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, // Only need movie_id
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 2: Countries (MovieInfo ⋈ InfoType='countries') ---
    // Filter: mi.info IN ('Sweden', 'Norway', 'Germany', 'Denmark', 'Swedish', 'Denish', 'Norwegian', 'German', 'USA', 'American')
    std::string countryFilter = 
        "info = 'Sweden' OR info = 'Norway' OR info = 'Germany' OR info = 'Denmark' OR "
        "info = 'Swedish' OR info = 'Denish' OR info = 'Norwegian' OR info = 'German' OR "
        "info = 'USA' OR info = 'American'";

    auto infoTypeCountry = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'countries'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter(countryFilter)
        .captureScanNodeId(miScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeCountry,
            "",
            {"movie_id"}, // Only movie_id needed
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 3: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // Filter: mi_idx.info > '6.0'
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .filter("info > '6.0'")
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 4: Kind (KindType='movie') ---
    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter("kind = 'movie'")
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title(>2010, filter title string, kind='movie') ⋈ KeywordBranch ⋈ CountryBranch ⋈ RatingBranch
    
    // Filter: (t.title LIKE '%murder%' OR t.title LIKE '%Murder%' OR t.title LIKE '%Mord%')
    std::string titleFilter = 
        "production_year > 2010 AND (title LIKE '%murder%' OR title LIKE '%Murder%' OR title LIKE '%Mord%')";

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter(titleFilter)
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"title_id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"rating", "title"}, 
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(rating) AS rating", 
             "min(title) AS western_dark_production"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ17(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id", "keyword"};
    std::vector<std::string> kindTypeColumns = {"id", "kind"};
    std::vector<std::string> movieInfoColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieInfoIdxColumns = {"movie_id", "info_type_id", "info"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year", "kind_id"};

    // 2. Get Row Types
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto kindTypeType = getKindTypeType(kindTypeColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieInfoIdxType = getMovieInfoIdxType(movieInfoIdxColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId it1ScanId, it2ScanId, kScanId, ktScanId;
    PlanNodeId miScanId, miIdxScanId, mkScanId, titleScanId;

    // --- Branch 1: Keywords (Keyword ⋈ MovieKeyword) ---
    // Filter: k.keyword IN ('murder', 'murder-in-title', 'blood', 'violence')
    std::string keywordFilter = 
        "keyword = 'murder' OR keyword = 'murder-in-title' OR keyword = 'blood' OR keyword = 'violence'";

    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .filter(keywordFilter)
        // Note: 'keyword IS NOT NULL' is implicitly covered by the value check, 
        // but can be added if strict adherence to SQL is desired. 
        // Velox handles value comparisons against null correctly (returning null/false).
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 2: Countries (MovieInfo ⋈ InfoType='countries') ---
    // Filter: mi.info IN ('Sweden', 'Norway', 'Germany', 'Denmark', 'Swedish', 'Danish', 'Norwegian', 'German', 'USA', 'American')
    std::string countryFilter = 
        "info = 'Sweden' OR info = 'Norway' OR info = 'Germany' OR info = 'Denmark' OR "
        "info = 'Swedish' OR info = 'Danish' OR info = 'Norwegian' OR info = 'German' OR "
        "info = 'USA' OR info = 'American'";

    auto infoTypeCountry = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'countries'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter(countryFilter)
        .captureScanNodeId(miScanId)
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeCountry,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 3: Ratings (MovieInfoIdx ⋈ InfoType='rating') ---
    // Filter: mi_idx.info < '8.5'
    auto infoTypeRating = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'rating'")
        .captureScanNodeId(it2ScanId)
        .planNode();
    planExt.scans.emplace_back(it2ScanId, IMDbTable::InfoType);

    auto movieInfoIdxBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoIdxType)
        .filter("info < '8.5'")
        .captureScanNodeId(miIdxScanId)
        .project({"movie_id", "info AS rating", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRating,
            "",
            {"movie_id", "rating"},
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miIdxScanId, IMDbTable::MovieInfoIdx);

    // --- Branch 4: Kind (KindType IN ('movie', 'episode')) ---
    std::string kindFilter = "kind = 'movie' OR kind = 'episode'";

    auto kindTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(kindTypeType)
        .filter(kindFilter)
        .captureScanNodeId(ktScanId)
        .planNode();
    planExt.scans.emplace_back(ktScanId, IMDbTable::KindType);

    // --- Main Pipeline ---
    // Title(>2005) ⋈ KindBranch ⋈ KeywordBranch ⋈ CountryBranch ⋈ RatingBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 2005")
        .captureScanNodeId(titleScanId)
        .project({"id AS title_id", "title", "production_year", "kind_id"})
        .joinSelector(
            algorithm,
            {"kind_id"},
            {"id"},
            kindTypeNode,
            "",
            {"title_id", "title", "production_year"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"title_id", "title", "production_year"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"title_id", "title", "production_year"}, 
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"title_id"},
            {"movie_id"},
            movieInfoIdxBranch,
            "",
            {"production_year", "rating", "title"}, 
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(rating) AS rating", 
             "min(title) AS north_european_dark_production"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ18(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> akaTitleColumns = {"movie_id"};
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto akaTitleType = getAkaTitleType(akaTitleColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId atScanId, cnScanId, ctScanId, it1ScanId, kScanId;
    PlanNodeId mcScanId, miScanId, mkScanId, titleScanId;

    // --- Branch 1: AkaTitle (Existence Check) ---
    auto akaTitleNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(akaTitleType)
        .captureScanNodeId(atScanId)
        .planNode();
    planExt.scans.emplace_back(atScanId, IMDbTable::AkaTitle);

    // --- Branch 2: Keywords (Keyword ⋈ MovieKeyword) ---
    // No filter on keyword text, just join existence
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 3: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Filters: mi.note LIKE '%internet%' AND mi.info LIKE 'USA:% 200%'
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter("note LIKE '%internet%'")
        .filter("info LIKE 'USA:% 200%'")
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id", "release_date"}, // Keep info (release date) for output
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 4: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filters: mc.note LIKE '%(200%)%' AND mc.note LIKE '%(worldwide)%'
    //          cn.country_code = '[us]'
    
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        // No filter on company type kind in SQL
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note LIKE '%(200%)%'")
        .filter("note LIKE '%(worldwide)%'")
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(>2000) ⋈ AkaTitle ⋈ KeywordBranch ⋈ ReleaseBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 2000")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            akaTitleNode,
            "",
            {"id", "title"}, // Join AkaTitle (existence check)
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, // Join Keywords (existence check)
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title", "release_date"}, // Join Release Dates (get 'info')
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"release_date", "title"}, // Join Companies (existence check)
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(release_date) AS release_date", 
             "min(title) AS internet_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ19(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> akaTitleColumns = {"movie_id"};
    std::vector<std::string> companyNameColumns = {"id", "country_code", "name"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id", "note"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto akaTitleType = getAkaTitleType(akaTitleColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId atScanId, cnScanId, ctScanId, it1ScanId, kScanId;
    PlanNodeId mcScanId, miScanId, mkScanId, titleScanId;

    // --- Branch 1: AkaTitle (Existence Check) ---
    auto akaTitleNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(akaTitleType)
        .captureScanNodeId(atScanId)
        .planNode();
    planExt.scans.emplace_back(atScanId, IMDbTable::AkaTitle);

    // --- Branch 2: Keywords (Keyword ⋈ MovieKeyword) ---
    // No specific keyword text filter, just join existence
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 3: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Filters: mi.note LIKE '%internet%' AND mi.info LIKE 'USA:% 200%'
    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter("note LIKE '%internet%'")
        .filter("info LIKE 'USA:% 200%'")
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id", "release_date"}, // Keep info (release date) for output
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 4: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filters: mc.note LIKE '%(200%)%' AND mc.note LIKE '%(worldwide)%'
    //          cn.country_code = '[us]' AND cn.name = 'YouTube'
    
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .filter("name = 'YouTube'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .filter("note LIKE '%(200%)%'")
        .filter("note LIKE '%(worldwide)%'")
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(2005-2010) ⋈ AkaTitle ⋈ KeywordBranch ⋈ ReleaseBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year BETWEEN 2005 AND 2010")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            akaTitleNode,
            "",
            {"id", "title"}, // Join AkaTitle (existence check)
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, // Join Keywords (existence check)
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title", "release_date"}, // Join Release Dates (get 'info')
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"release_date", "title"}, // Join Companies (existence check)
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(release_date) AS release_date", 
             "min(title) AS youtube_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

PlanExt getIMDbQ20(bool filtersAsNode, JoinablePlanBuilder::JoinAlgorithm algorithm)
{
    PlanExt planExt;

    // 1. Define Columns
    std::vector<std::string> akaTitleColumns = {"movie_id"};
    std::vector<std::string> companyNameColumns = {"id", "country_code"};
    std::vector<std::string> companyTypeColumns = {"id"};
    std::vector<std::string> infoTypeColumns = {"id", "info"};
    std::vector<std::string> keywordColumns = {"id"};
    std::vector<std::string> movieCompaniesColumns = {
        "movie_id", "company_id", "company_type_id"};
    std::vector<std::string> movieInfoColumns = {
        "movie_id", "info_type_id", "info", "note"};
    std::vector<std::string> movieKeywordColumns = {"movie_id", "keyword_id"};
    std::vector<std::string> titleColumns = {"id", "title", "production_year"};

    // 2. Get Row Types
    auto akaTitleType = getAkaTitleType(akaTitleColumns);
    auto companyNameType = getCompanyNameType(companyNameColumns);
    auto companyTypeType = getCompanyTypeType(companyTypeColumns);
    auto infoTypeType = getInfoTypeType(infoTypeColumns);
    auto keywordType = getKeywordType(keywordColumns);
    auto movieCompaniesType = getMovieCompaniesType(movieCompaniesColumns);
    auto movieInfoType = getMovieInfoType(movieInfoColumns);
    auto movieKeywordType = getMovieKeywordType(movieKeywordColumns);
    auto titleType = getTitleType(titleColumns);

    auto gen = std::make_shared<PlanNodeIdGenerator>();

    // Scan IDs
    PlanNodeId atScanId, cnScanId, ctScanId, it1ScanId, kScanId;
    PlanNodeId mcScanId, miScanId, mkScanId, titleScanId;

    // --- Branch 1: AkaTitle (Existence Check) ---
    auto akaTitleNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(akaTitleType)
        .captureScanNodeId(atScanId)
        .planNode();
    planExt.scans.emplace_back(atScanId, IMDbTable::AkaTitle);

    // --- Branch 2: Keywords (Keyword ⋈ MovieKeyword) ---
    // Just existence check (inner join implies k.id = mk.keyword_id)
    auto keywordNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(keywordType)
        .captureScanNodeId(kScanId)
        .planNode();
    planExt.scans.emplace_back(kScanId, IMDbTable::Keyword);

    auto keywordBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieKeywordType)
        .captureScanNodeId(mkScanId)
        .joinSelector(
            algorithm,
            {"keyword_id"},
            {"id"},
            keywordNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mkScanId, IMDbTable::MovieKeyword);

    // --- Branch 3: Release Dates (MovieInfo ⋈ InfoType='release dates') ---
    // Filter: mi.note LIKE '%internet%'
    // Filter: mi.info LIKE 'USA:% 199%' OR mi.info LIKE 'USA:% 200%'
    std::string releaseDateFilter = 
        "note LIKE '%internet%' AND "
        "(info LIKE 'USA:% 199%' OR info LIKE 'USA:% 200%') AND "
        "info IS NOT NULL";

    auto infoTypeRelease = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(infoTypeType)
        .filter("info = 'release dates'")
        .captureScanNodeId(it1ScanId)
        .planNode();
    planExt.scans.emplace_back(it1ScanId, IMDbTable::InfoType);

    auto movieInfoBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieInfoType)
        .filter(releaseDateFilter)
        .captureScanNodeId(miScanId)
        .project({"movie_id", "info AS release_date", "info_type_id"})
        .joinSelector(
            algorithm,
            {"info_type_id"},
            {"id"},
            infoTypeRelease,
            "",
            {"movie_id", "release_date"}, // Keep info (release date) for projection
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(miScanId, IMDbTable::MovieInfo);

    // --- Branch 4: Companies (MovieCompanies ⋈ CompanyType ⋈ CompanyName) ---
    // Filter: cn.country_code = '[us]'
    
    auto companyTypeNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyTypeType)
        // No filter on kind
        .captureScanNodeId(ctScanId)
        .planNode();
    planExt.scans.emplace_back(ctScanId, IMDbTable::CompanyType);

    auto companyNameNode = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(companyNameType)
        .filter("country_code = '[us]'")
        .captureScanNodeId(cnScanId)
        .planNode();
    planExt.scans.emplace_back(cnScanId, IMDbTable::CompanyName);

    auto companiesBranch = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(movieCompaniesType)
        .captureScanNodeId(mcScanId)
        .joinSelector(
            algorithm,
            {"company_type_id"},
            {"id"},
            companyTypeNode,
            "",
            {"movie_id", "company_id"},
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"company_id"},
            {"id"},
            companyNameNode,
            "",
            {"movie_id"}, 
            core::JoinType::kInner)
        .planNode();
    planExt.scans.emplace_back(mcScanId, IMDbTable::MovieCompanies);

    // --- Main Pipeline ---
    // Title(>1990) ⋈ AkaTitle ⋈ KeywordBranch ⋈ ReleaseBranch ⋈ CompaniesBranch

    auto plan = JoinablePlanBuilder(gen)
        .filtersAsNode(filtersAsNode)
        .tableScan(titleType)
        .filter("production_year > 1990")
        .captureScanNodeId(titleScanId)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            akaTitleNode,
            "",
            {"id", "title"}, // Join AkaTitle
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            keywordBranch,
            "",
            {"id", "title"}, // Join Keywords
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            movieInfoBranch,
            "",
            {"id", "title", "release_date"}, // Join Release Dates
            core::JoinType::kInner)
        .joinSelector(
            algorithm,
            {"id"},
            {"movie_id"},
            companiesBranch,
            "",
            {"release_date", "title"}, // Join Companies
            core::JoinType::kInner)
        .partialAggregation(
            {}, 
            {"min(release_date) AS release_date", 
             "min(title) AS modern_american_internet_movie"})
        .localPartition({})
        .finalAggregation()
        .planNode();

    planExt.scans.emplace_back(titleScanId, IMDbTable::Title);
    planExt.plan = plan.node;

    return planExt;
}

static std::vector<std::string> mergeColumnNames(
    const std::vector<std::string> &firstColumnVector,
    const std::vector<std::string> &secondColumnVector)
{
    std::vector<std::string> mergedColumnVector = std::move(firstColumnVector);
    mergedColumnVector.insert(
        mergedColumnVector.end(),
        secondColumnVector.begin(),
        secondColumnVector.end());
    return mergedColumnVector;
}

/// DWRF does not support Date type and Varchar is used.
/// Return the Date filter expression as per data format.
static std::string formatDateFilter(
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
