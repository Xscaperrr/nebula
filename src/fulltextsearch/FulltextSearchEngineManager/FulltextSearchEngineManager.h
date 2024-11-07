#ifndef NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H
#define NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H

#include <filesystem>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "interface/gen-cpp2/meta_types.h"
#include "tantivysearch/src/lib.rs.h"

class FulltextSearchEngineManager {
  using string = std::string;
  using FTMAP = std::unordered_map<int32_t, std::unordered_map<string, SearchEngine*>>;
  using IndexMap = std::unordered_map<basic_string<char>, nebula::meta::cpp2::FTIndex>;

 public:
 explicit FulltextSearchEngineManager(const std::string& path_string);
 ~FulltextSearchEngineManager();
 bool addEngine(int32_t spaceId,const string& indexName);
 bool removeEngine(int32_t spaceId,const string& indexName);
 bool removeAllEngine(int32_t spaceId);
 bool resetEngine(int32_t spaceId, const string& indexName);
 SearchEngine* getEngine(int32_t spaceId, const string& indexName);
 FTMAP genTagMap(int32_t spaceId, const IndexMap& ftIndexes);
 std::unordered_map<string, SearchEngine*> genEdgeMap(int32_t spaceId,
                                                      int32_t edge_type,
                                                      const IndexMap& ftIndexes);

private:
 std::filesystem::path root_;
 std::unordered_map<int32_t, std::unordered_map<string, SearchEngine*>> engines_;
};
class FTUtils {
  using FTIndex = nebula::meta::cpp2::FTIndex;
  using FTMAP = std::unordered_map<int32_t, std::unordered_map<string, SearchEngine*>>;

 public:
  static void doCommit(const FTMAP& ftMap);
  static void doCommit(const std::unordered_map<string, SearchEngine*>& ftMap);
  static void doCommit(const std::vector<SearchEngine*>& engines);
  static string fulltextIndexVal(const std::vector<string>& fields,
                                 const std::vector<string>& propMaps,
                                 const std::vector<nebula::Value>& props);
};

#endif  // NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H
