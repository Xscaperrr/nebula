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

 public:
 explicit FulltextSearchEngineManager(const std::string& path_string);
 ~FulltextSearchEngineManager();
 bool addEngine(int32_t spaceId,const string& indexName);
 bool removeEngine(int32_t spaceId,const string& indexName);
 bool removeAllEngine(int32_t spaceId);
 bool resetEngine(int32_t spaceId, const string& indexName);
 SearchEngine* getEngine(int32_t spaceId, const string& indexName);

private:
 std::filesystem::path root_;
 std::unordered_map<int32_t, std::unordered_map<string, SearchEngine*>> engines_;
};
class FTUtils {
  using FTMAP = std::unordered_map<int32_t, std::unordered_map<string, SearchEngine*>>;

 public:
  static void doCommit(const FTMAP& ftMap);
};

#endif  // NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H
