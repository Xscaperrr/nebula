//
// Created by l30059514 on 2024/11/4.
//

#include "RebuildTagFTIndexTask.h"

#include "common/base/Logging.h"

DECLARE_uint32(raft_heartbeat_interval_secs);

namespace nebula {
namespace storage {

bool RebuildTagFTIndexTask::check() {
  return env_->kvstore_ != nullptr && env_->indexMan_->getFtManager() != nullptr;
}

ErrorOr<nebula::cpp2::ErrorCode, std::vector<AdminSubTask>> RebuildTagFTIndexTask::genSubTasks() {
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
      if (schema_id.getType() != nebula::cpp2::SchemaID::Type::tag_id) {
        continue;
      }
      ftm->removeEngine(spaceId, ftName);
      ftm->addEngine(spaceId, ftName);
      const auto tag_id = schema_id.get_tag_id();
      if (ftMap.find(tag_id) == ftMap.end()) {
        ftMap[tag_id] = std::unordered_map<string, SearchEngine*>();
      }
      ftMap[tag_id][ftName] = ftm->getEngine(spaceId, ftName);
    }
  } else {
    ftm->removeAllEngine(spaceId);
    for (const auto& [ftName, ftIndex] : ftIndexes) {
      const auto schema_id = ftIndex.get_depend_schema();
      if (schema_id.getType() == nebula::cpp2::SchemaID::Type::edge_type) {
        continue;
      }
      const auto tag_id = schema_id.get_tag_id();
      if (ftMap.find(tag_id) == ftMap.end()) {
        ftMap[tag_id] = std::unordered_map<string, SearchEngine*>();
      }
      ftm->addEngine(spaceId, ftName);
      ftMap[tag_id][ftName] = ftm->getEngine(spaceId, ftName);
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

nebula::cpp2::ErrorCode RebuildTagFTIndexTask::buildFTIndexGlobal(GraphSpaceID space,
                                                                  PartitionID part,
                                                                  const FTIndexMap& ftIndexes,
                                                                  const FTMAP& ftMap) {
  auto vidSizeRet = env_->schemaMan_->getSpaceVidLen(space);
  if (!vidSizeRet.ok()) {
    LOG(INFO) << "Get VID Size Failed";
    return nebula::cpp2::ErrorCode::E_STORE_FAILURE;
  }
  auto schemasRet = env_->schemaMan_->getAllLatestVerTagSchema(space);
  if (!schemasRet.ok()) {
    LOG(INFO) << "Get space tag schema failed";
    return nebula::cpp2::ErrorCode::E_TAG_NOT_FOUND;
  }
  auto schemas = schemasRet.value();

  auto vidSize = vidSizeRet.value();
  std::unique_ptr<kvstore::KVIterator> iter;
  auto prefix = NebulaKeyUtils::tagPrefix(part);
  auto ret = env_->kvstore_->prefix(space, part, prefix, &iter);
  if (ret != nebula::cpp2::ErrorCode::SUCCEEDED) {
    LOG(INFO) << "Processing Part " << part << " Failed";
    return ret;
  }
  RowReaderWrapper reader;

  while (iter && iter->valid()) {
    auto key = iter->key();
    auto val = iter->val();

    auto tagID = NebulaKeyUtils::getTagId(vidSize, key);

    // Check whether this record contains the index of indexId
    if (ftMap.find(tagID) == ftMap.end()) {
      VLOG(1) << "This record is not built index.";
      iter->next();
      continue;
    }

    auto vertex = NebulaKeyUtils::getVertexId(vidSize, key);
    VLOG(1) << "Tag ID " << tagID << " Vertex ID " << vertex;

    reader = RowReaderWrapper::getTagPropReader(env_->schemaMan_, space, tagID, val);
    if (reader == nullptr) {
      iter->next();
      continue;
    }

    auto schemaIter = schemas.find(tagID);
    if (schemaIter == schemas.end()) {
      LOG(WARNING) << "Space " << space << ", tag " << tagID << " invalid";
      iter->next();
      continue;
    }
    auto* schema = schemaIter->second.get();

    auto ttlProp = CommonUtils::ttlProps(schema);
    if (ttlProp.first && CommonUtils::checkDataExpiredForTTL(
                             schema, reader.get(), ttlProp.second.second, ttlProp.second.first)) {
      VLOG(1) << "ttl expired : "
              << "Tag ID " << tagID << " Vertex ID " << vertex;
      iter->next();
      continue;
    }

    for (const auto& [ftName, engine] : ftMap.at(tagID)) {
      auto& fields = ftIndexes.at(ftName).get_fields();
      std::string data;
      for (auto& field : fields) {
        data.append(" ");
        data.append(reader.getValueByName(field).getStr());
      }
      engine->write(vertex.toString().c_str(), data.c_str());
      //      engine->commit();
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