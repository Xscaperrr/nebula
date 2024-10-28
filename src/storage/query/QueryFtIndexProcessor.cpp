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
  for (auto& data : res){
    Row row;
    row.values.emplace_back(std::string (data.get_title()));
    row.values.emplace_back(data.get_score());
    resultDataSet_.rows.emplace_back(std::move(row));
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
  resultDataSet_.colNames.emplace_back(kVid);
  resultDataSet_.colNames.emplace_back("_score");
//  resultDataSet_.colNames
  return nebula::cpp2::ErrorCode::SUCCEEDED;
}


void QueryFtIndexProcessor::onProcessFinished() {
  resp_.props_ref() = std::move(resultDataSet_);
}

}  // namespace storage
}  // namespace nebula
#include "QueryFtIndexProcessor.h"
