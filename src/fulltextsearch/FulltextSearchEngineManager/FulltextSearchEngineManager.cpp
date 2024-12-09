#include "FulltextSearchEngineManager.h"

namespace fs = std::filesystem;

FulltextSearchEngineManager::FulltextSearchEngineManager(const std::string& path_string) {
  fs::path path = path_string;
  if (! exists(path)){
    fs::create_directories(path);
  }
  root_=path;
  for (const auto& dir : fs::directory_iterator(path)) {
    if (!dir.is_directory()) continue;
    std::string dir_name = dir.path().filename().string();
    int spaceId;
    try {
      spaceId = std::stoi(dir_name);
    } catch (std::invalid_argument&) {
      continue;
    }
    if (engines_.find(spaceId) == engines_.end()) {
      engines_.emplace(spaceId, std::unordered_map<string, SearchEngine*>());
    }
    for (const auto& subdir : fs::directory_iterator(dir.path())) {
      if (!subdir.is_directory()) continue;
      auto subdir_name = subdir.path().string();
      auto index_name = subdir.path().filename().string();
      //将rust智能指针转化为c++原始指针
      engines_[spaceId].emplace(index_name, load_search_engine(subdir_name.c_str()).into_raw());
    }
  }
}

bool FulltextSearchEngineManager::addEngine(int32_t spaceId, const string& indexName) {
  auto path = root_ / std::to_string(spaceId) / indexName;
  if (engines_.find(spaceId) == engines_.end()) {
    engines_.emplace(spaceId, std::unordered_map<string, SearchEngine*>());
  } else if (engines_[spaceId].find(indexName) != engines_[spaceId].end()) {
    return false;
  }
  if (exists(path)) {
    return false;
  }
  engines_[spaceId].emplace(indexName, new_search_engine(path.c_str()).into_raw());
  return true;
}

bool FulltextSearchEngineManager::removeEngine(int32_t spaceId, const string& indexName) {
  if (engines_.find(spaceId) == engines_.end() ||
      engines_[spaceId].find(indexName) == engines_[spaceId].end()) {
    return false;
  }
  {
    auto box = rust::Box<SearchEngine>::from_raw(engines_[spaceId][indexName]);
  }
  engines_[spaceId].erase(indexName);
  auto path = root_ / std::to_string(spaceId) / indexName;
  if (exists(path)) {
    remove_all(path);
  }
  return true;
}

FulltextSearchEngineManager::~FulltextSearchEngineManager() {
  for (auto& spaceEngines : engines_){
    for (const auto& engine_pair : spaceEngines.second){
      // 将c++指针转换回rust智能指针,以析构SearchEngine指针
      auto box =rust::Box<SearchEngine>::from_raw(engine_pair.second);
    }
  }
}

SearchEngine* FulltextSearchEngineManager::getEngine(int32_t spaceId, const string& indexName) {
  if (engines_.find(spaceId) == engines_.end() ||
      engines_[spaceId].find(indexName) == engines_[spaceId].end()) {
    return nullptr;
  }
  return engines_[spaceId][indexName];
}

bool FulltextSearchEngineManager::removeAllEngine(int32_t spaceId) {
  if (engines_.find(spaceId) == engines_.end()) {
    return false;
  }
  for (const auto& engine_pair : engines_[spaceId]) {
    // 将c++指针转换回rust智能指针,以析构SearchEngine指针
    auto box = rust::Box<SearchEngine>::from_raw(engine_pair.second);
  }
  engines_[spaceId].clear();
  auto path = root_ / std::to_string(spaceId);
  if (exists(path)) {
    remove_all(path);
  }
  return true;
}

bool FulltextSearchEngineManager::resetEngine(int32_t spaceId, const string& indexName) {
  if (engines_.find(spaceId) == engines_.end() ||
      engines_[spaceId].find(indexName) == engines_[spaceId].end()) {
    return false;
  }
  engines_[spaceId][indexName]->remove_all();
  engines_[spaceId][indexName]->commit();
  return true;
}

FulltextSearchEngineManager::FTMAP FulltextSearchEngineManager::genTagMap(
    int32_t spaceId,
    const std::unordered_map<basic_string<char>, nebula::meta::cpp2::FTIndex>& ftIndexes) {
  auto ftMap = FTMAP();
  for (auto& [ftName, ftIndex] : ftIndexes) {
    const auto schema_id = ftIndex.get_depend_schema();
    if (schema_id.getType() != nebula::cpp2::SchemaID::Type::tag_id) {
      continue;
    }
    const auto tag_id = schema_id.get_tag_id();
    if (ftMap.find(tag_id) == ftMap.end()) {
      ftMap[tag_id] = std::unordered_map<string, SearchEngine*>();
    }
    if (!getEngine(spaceId, ftName)) {
      addEngine(spaceId, ftName);
    }
    ftMap[tag_id][ftName] = getEngine(spaceId, ftName);
  }
  return ftMap;
}

std::unordered_map<string, SearchEngine*> FulltextSearchEngineManager::genEdgeMap(
    int32_t spaceId, int32_t edge_type, const FulltextSearchEngineManager::IndexMap& ftIndexes) {
  auto ftMap = std::unordered_map<string, SearchEngine*>();
  for (auto& [ftName, ftIndex] : ftIndexes) {
    const auto schema_id = ftIndex.get_depend_schema();
    if (schema_id.getType() == nebula::cpp2::SchemaID::Type::tag_id ||
        schema_id.get_edge_type() != edge_type) {
      continue;
    }
    if (!getEngine(spaceId, ftName)) {
      addEngine(spaceId, ftName);
    }
    ftMap[ftName] = getEngine(spaceId, ftName);
  }
  return ftMap;
}

void FTUtils::doCommit(const FTMAP& ftMap) {
  for (const auto& name_map : ftMap) {
    for (const auto& engine_map : name_map.second) {
      engine_map.second->commit();
    }
  }
}

void FTUtils::doCommit(const std::unordered_map<string, SearchEngine*>& ftMap) {
  for (auto& engine_pair : ftMap) {
    engine_pair.second->commit();
  }
}

string FTUtils::fulltextIndexVal(const std::vector<string>& fields,
                                 const std::vector<string>& propMaps,
                                 const std::vector<nebula::Value>& props) {
  std::string ft_data;
  for (size_t i = 0; i < propMaps.size(); i++) {
    if (std::find(fields.begin(), fields.end(), propMaps[i]) != fields.end()) {
      ft_data.append(" ");
      ft_data.append(props[i].getStr());
    }
  }
  return ft_data;
}
void FTUtils::doCommit(const std::vector<SearchEngine*>& engines) {
  for (auto engine : engines) {
    engine->commit();
  }
}
