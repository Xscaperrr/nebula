#ifndef NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H
#define NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H

#include <vector>
#include <unordered_map>
#include <filesystem>
#include <string>
#include <iostream>

//#include "tantivysearch/src/lib.rs.h"
#include "../tantivysearch/src/lib.rs.h"
namespace fs = std::filesystem;
using string = std::string;

class FulltextSearchEngineManager {
 public:
 FulltextSearchEngineManager(const std::string& path_string);
 ~FulltextSearchEngineManager();
 bool addEngine(int32_t spaceId,const string& indexName);
 bool removeEngine(int32_t spaceId,const string& indexName);
 void write(int32_t spaceId,const string& indexName,std::vector<string> data);
 void remove(int32_t spaceId,const string& indexName,std::vector<string> data);
SearchEngine* getEngine(int32_t spaceId,const string& indexName);
 static bool test(){return false;}
 private:
  fs::path root_;
  std::unordered_map<int32_t ,std::unordered_map<string,SearchEngine*>> engines_;
};


#endif  // NEBULA_GRAPH_FULLTEXTSEARCHENGINEMANAGER_H
