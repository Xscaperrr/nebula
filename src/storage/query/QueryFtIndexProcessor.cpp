#include "storage/query/QueryFtIndexProcessor.h"

#include "common/memory/MemoryTracker.h"

namespace nebula {
namespace storage {

ProcessorCounters kQueryFtIndexCounters;

void QueryFtIndexProcessor::process(const cpp2::QueryFtIndexRequest& req) {
  if (executor_ != nullptr) {
    executor_->add(
        [this, req]() { MemoryCheckScope wrapper(this, [this, req] { this->doProcess(req); }); });
  } else {
    doProcess(req);
  }
}

void QueryFtIndexProcessor::doProcess(const cpp2::QueryFtIndexRequest& req) {
  spaceId_ = req.get_space_id();
  // Negative number means no limit
  const auto rawLimit = req.limit_ref().value_or(-1);
  limit_ = rawLimit < 0 ? 10000 : rawLimit;
  auto retCode = getSpaceVidLen(spaceId_);
  if (retCode != nebula::cpp2::ErrorCode::SUCCEEDED) {
    onFinished();
    return;
  }
  this->planContext_ = std::make_unique<PlanContext>(
      this->env_, spaceId_, this->spaceVidLen_, this->isIntId_, req.common_ref());

  retCode = checkAndBuildContexts(req);
  if (retCode != nebula::cpp2::ErrorCode::SUCCEEDED) {
    onFinished();
    return;
  }
  auto ftName=req.get_ft_index_name();
  auto space_id = req.get_space_id();
  auto Ftm = this->env_->indexMan_->getFtManager();
  auto engine = Ftm->getEngine(space_id,ftName);
  auto res = engine->search(req.get_query_content(),limit_);
  if (isEdge_) {
    auto ret = env_->schemaMan_->getSpaceVidLen(spaceId_);
    if (!ret.ok()) {
      LOG(ERROR) << ret.status();
      onProcessFinished();
      onFinished();
    }
    auto spaceVidLen = ret.value();
    auto ftRet = env_->indexMan_->getFTIndexes(spaceId_);
    if (!ftRet.ok()) {
      LOG(ERROR) << ftRet.status();
      return;
    }
    auto ftIndexes = std::move(ftRet).value();
    auto edge_type = ftIndexes[ftName].get_depend_schema().get_edge_type();
    for (auto& data : res) {
      Edge edge;
      auto edgeKey = std::string(data.get_title().data(), 2 * spaceVidLen + 8);
      auto src = string(edgeKey.substr(0, spaceVidLen).c_str());
      auto dst = string(edgeKey.substr(spaceVidLen, spaceVidLen).c_str());

      edge.src = src;
      edge.dst = dst;
      edge.ranking = stol(edgeKey.substr(2 * spaceVidLen, edgeKey.size() - 2 * spaceVidLen));
      edge.type = edge_type;
      resultDataSet_.rows.emplace_back(Row({std::move(edge), data.get_score()}));
    }
  } else {
    for (auto& data : res) {
      //    Row row;
      //    row.values.emplace_back(std::string (data.get_title()));
      //    row.values.emplace_back(data.get_score());
      resultDataSet_.rows.emplace_back(Row({std::string(data.get_title()), data.get_score()}));
    }
  }
  onProcessFinished();
  onFinished();
}

nebula::cpp2::ErrorCode QueryFtIndexProcessor::checkAndBuildContexts(const cpp2::QueryFtIndexRequest& req){

  auto ftName=req.get_ft_index_name();
  auto space_id = req.get_space_id();
  auto Ftm = this->env_->indexMan_->getFtManager();
  auto engine = Ftm->getEngine(space_id,ftName);
  if (!engine){
    return nebula::cpp2::ErrorCode::E_INDEX_NOT_FOUND;
  }
  auto ftRet = env_->indexMan_->getFTIndexes(spaceId_);
  if (!ftRet.ok()) {
    LOG(ERROR) << ftRet.status();
    return nebula::cpp2::ErrorCode::E_INDEX_NOT_FOUND;
  }
  auto ftIndexes = std::move(ftRet).value();
  if (ftIndexes.find(ftName) == ftIndexes.end()) {
    return nebula::cpp2::ErrorCode::E_INDEX_NOT_FOUND;
  }
  isEdge_ = (ftIndexes.at(ftName).get_depend_schema().getType() ==
             nebula::cpp2::SchemaID::Type::edge_type);
  resultDataSet_.colNames.emplace_back("id");
  resultDataSet_.colNames.emplace_back("score");
  return nebula::cpp2::ErrorCode::SUCCEEDED;
}


void QueryFtIndexProcessor::onProcessFinished() {
  resp_.props_ref() = std::move(resultDataSet_);
}

}  // namespace storage
}  // namespace nebula
#include "QueryFtIndexProcessor.h"
