//
// Created by l30059514 on 2024/11/4.
//

#include "RebuildEdgeFTJobExecutor.h"

#include "common/utils/MetaKeyUtils.h"
namespace nebula {
namespace meta {

folly::Future<Status> RebuildEdgeFTJobExecutor::executeInternal(HostAddr&& address,
                                                                std::vector<PartitionID>&& parts) {
  folly::Promise<Status> pro;
  auto f = pro.getFuture();
  adminClient_
      ->addTask(cpp2::JobType::REBUILD_EDGE_FULLTEXT_INDEX,
                jobId_,
                taskId_++,
                space_,
                std::move(address),
                taskParameters_,
                std::move(parts))
      .then([pro = std::move(pro)](auto&& t) mutable {
        CHECK(!t.hasException());
        auto status = std::move(t).value();
        if (status.ok()) {
          pro.setValue(Status::OK());
        } else {
          pro.setValue(status.status());
        }
      });
  return f;
}
nebula::cpp2::ErrorCode RebuildEdgeFTJobExecutor::prepare() {
  // The value of paras_ are index name
  auto spaceRet = spaceExist();
  if (spaceRet != nebula::cpp2::ErrorCode::SUCCEEDED) {
    LOG(INFO) << "Can't find the space, spaceId " << space_;
    return spaceRet;
  }
  std::string indexValue;

  for (auto& para : paras_) {
    auto indexKey = MetaKeyUtils::fulltextIndexKey(para);
    auto retCode = kvstore_->get(kDefaultSpaceId, kDefaultPartId, indexKey, &indexValue);
    if (retCode != nebula::cpp2::ErrorCode::SUCCEEDED) {
      LOG(INFO) << "Get indexKey error indexName: " << para
                << " error: " << apache::thrift::util::enumNameSafe(retCode);
      return retCode;
    }
    taskParameters_.emplace_back(para);
  }
  return nebula::cpp2::ErrorCode::SUCCEEDED;
}

}  // namespace meta
}  // namespace nebula