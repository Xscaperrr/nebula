//
// Created by l30059514 on 2024/11/4.
//

#include "RebuildEdgeFTIndexTask.h"

#include "common/base/Logging.h"

DECLARE_uint32(raft_heartbeat_interval_secs);

namespace nebula {
namespace storage {

bool RebuildEdgeFTIndexTask::check() {
  return env_->kvstore_ != nullptr && env_->indexMan_->getFtManager() != nullptr;
}

ErrorOr<nebula::cpp2::ErrorCode, std::vector<AdminSubTask>> RebuildEdgeFTIndexTask::genSubTasks() {
  std::vector<AdminSubTask> tasks;
  auto spaceId = *ctx_.parameters_.space_id_ref();
  VLOG(1) << "Begin rebuild fulltext indexes, space : " << spaceId;
  auto parts = *ctx_.parameters_.parts_ref();
  auto ftRet = env_->indexMan_->getFTIndexes(spaceId);
  if (!ftRet.ok()) {
    return nebula::cpp2::ErrorCode::E_INDEX_NOT_FOUND;
  }
  auto ftIndexes = std::move(ftRet.value());
  auto ftMap = FTMAP();
  auto ftm = env_->indexMan_->getFtManager();

  auto specific_paras = ctx_.parameters_.task_specific_paras_ref();
  if (specific_paras.has_value() || !specific_paras->empty()) {
    for (auto& ftName : *specific_paras) {
      if (ftIndexes.find(ftName) == ftIndexes.end()) {
        LOG(WARNING) << "Invalid fulltext index!";
        continue;
      }
      auto schema_id = ftIndexes.at(ftName).get_depend_schema();
      if (schema_id.getType() != nebula::cpp2::SchemaID::Type::edge_type) {
        continue;
      }
      ftm->removeEngine(spaceId, ftName);
      ftm->addEngine(spaceId, ftName);
      const auto edge_type = schema_id.get_edge_type();
      if (ftMap.find(edge_type) == ftMap.end()) {
        ftMap[edge_type] = std::unordered_map<string, SearchEngine*>();
      }
      ftMap[edge_type][ftName] = ftm->getEngine(spaceId, ftName);
    }
  } else {
    ftm->removeAllEngine(spaceId);
    for (const auto& [ftName, ftIndex] : ftIndexes) {
      const auto schema_id = ftIndex.get_depend_schema();
      if (schema_id.getType() != nebula::cpp2::SchemaID::Type::edge_type) {
        continue;
      }
      const auto edge_type = schema_id.get_edge_type();
      if (ftMap.find(edge_type) == ftMap.end()) {
        ftMap[edge_type] = std::unordered_map<string, SearchEngine*>();
      }
      ftm->addEngine(spaceId, ftName);
      ftMap[edge_type][ftName] = ftm->getEngine(spaceId, ftName);
    }
  }
  for (const auto& part : parts) {
    TaskFunction task = [this, spaceId, part, ftIndexes, ftMap] {
      return buildFTIndexGlobal(spaceId, part, ftIndexes, ftMap);
    };
    tasks.emplace_back(std::move(task));
  }
  return tasks;
}

nebula::cpp2::ErrorCode RebuildEdgeFTIndexTask::buildFTIndexGlobal(GraphSpaceID space,
                                                                   PartitionID part,
                                                                   const FTIndexMap& ftIndexes,
                                                                   const FTMAP& ftMap) {
  auto vidSizeRet = env_->schemaMan_->getSpaceVidLen(space);
  if (!vidSizeRet.ok()) {
    LOG(INFO) << "Get VID Size Failed";
    return nebula::cpp2::ErrorCode::E_STORE_FAILURE;
  }
  auto schemasRet = env_->schemaMan_->getAllLatestVerEdgeSchema(space);
  if (!schemasRet.ok()) {
    LOG(INFO) << "Get space tag schema failed";
    return nebula::cpp2::ErrorCode::E_TAG_NOT_FOUND;
  }
  auto schemas = schemasRet.value();

  auto vidSize = vidSizeRet.value();
  std::unique_ptr<kvstore::KVIterator> iter;
  auto prefix = NebulaKeyUtils::edgePrefix(part);
  auto ret = env_->kvstore_->prefix(space, part, prefix, &iter);
  if (ret != nebula::cpp2::ErrorCode::SUCCEEDED) {
    LOG(INFO) << "Processing Part " << part << " Failed";
    return ret;
  }
  RowReaderWrapper reader;

  while (iter && iter->valid()) {
    auto key = iter->key();
    auto val = iter->val();

    auto edgeType = NebulaKeyUtils::getEdgeType(vidSize, key);

    // Check whether this record contains the index of indexId
    if (ftMap.find(edgeType) == ftMap.end()) {
      VLOG(1) << "This record is not built index.";
      iter->next();
      continue;
    }

    auto src_vertex = NebulaKeyUtils::getSrcId(vidSize, key);
    auto dst_vertex = NebulaKeyUtils::getDstId(vidSize, key);
    auto rank = NebulaKeyUtils::getRank(vidSize, key);
    VLOG(1) << "Edge Type " << edgeType << " Src Vertex " << src_vertex << " Dst Vertex"
            << dst_vertex;

    reader = RowReaderWrapper::getEdgePropReader(env_->schemaMan_, space, edgeType, val);
    if (reader == nullptr) {
      iter->next();
      continue;
    }

    auto schemaIter = schemas.find(edgeType);
    if (schemaIter == schemas.end()) {
      LOG(WARNING) << "Space " << space << ", edge type  " << edgeType << " invalid";
      iter->next();
      continue;
    }
    auto* schema = schemaIter->second.get();

    auto ttlProp = CommonUtils::ttlProps(schema);
    if (ttlProp.first && CommonUtils::checkDataExpiredForTTL(
                             schema, reader.get(), ttlProp.second.second, ttlProp.second.first)) {
      VLOG(1) << "ttl expired : "
              << "Edge Type " << edgeType << " Src Vertex " << src_vertex << " Dst Vertex"
              << dst_vertex;
      iter->next();
      continue;
    }

    auto src_id = std::string(src_vertex, 0, vidSize);
    auto dst_id = std::string(dst_vertex, 0, vidSize);
    src_id.resize(vidSize);
    dst_id.resize(vidSize);
    auto fulltext_key = src_id + dst_id + std::to_string(rank);
    for (const auto& [ftName, engine] : ftMap.at(edgeType)) {
      const auto& fields = ftIndexes.at(ftName).get_fields();
      std::string data;
      for (const auto& field : fields) {
        data.append(" ");
        data.append(reader.getValueByName(field).getStr());
      }
      engine->write(fulltext_key, data);
    }
    iter->next();
  }

  for (auto& m : ftMap) {
    for (auto& mm : m.second) {
      mm.second->commit();
      VLOG(1) << folly::sformat("Commit ft index --- part:{}", part);
    }
  }
  return nebula::cpp2::ErrorCode::SUCCEEDED;
}

}  // namespace storage
}  // namespace nebula