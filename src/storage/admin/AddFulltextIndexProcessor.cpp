//
// Created by l30059514 on 2024/11/7.
//

#include "AddFulltextIndexProcessor.h"

namespace nebula {
namespace storage {

void AddFulltextIndexProcessor::process(const cpp2::AddFulltextIndexReq& req) {
  auto spaceId = req.get_space_id();
  auto ft_name = req.get_fulltext_name();
  auto ftm = env_->indexMan_->getFtManager();
  auto ret = ftm->addEngine(spaceId, ft_name);
  this->resp_.code_ref() =
      (ret) ? nebula::cpp2::ErrorCode::SUCCEEDED : nebula::cpp2::ErrorCode::E_UNKNOWN;
  onFinished();
}

void AddFulltextIndexProcessor::onFinished() {
  this->promise_.setValue(std::move(resp_));
  delete this;
}

}  // namespace storage
}  // namespace nebula