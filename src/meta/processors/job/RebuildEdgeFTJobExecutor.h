//
// Created by l30059514 on 2024/11/4.
//

#ifndef NEBULA_GRAPH_REBUILDEDGEFTJOBEXECUTOR_H
#define NEBULA_GRAPH_REBUILDEDGEFTJOBEXECUTOR_H

#include "meta/processors/job/RebuildJobExecutor.h"

namespace nebula {
namespace meta {

class RebuildEdgeFTJobExecutor : public RebuildJobExecutor {
 public:
  RebuildEdgeFTJobExecutor(GraphSpaceID space,
                           JobID jobId,
                           kvstore::KVStore* kvstore,
                           AdminClient* adminClient,
                           const std::vector<std::string>& paras)
      : RebuildJobExecutor(space, jobId, kvstore, adminClient, std::move(paras)) {}

  nebula::cpp2::ErrorCode prepare() override;

  nebula::cpp2::ErrorCode stop() override {
    // Unlike rebuild tag/edge idnex, rebuild full text job is not stoppable
    return nebula::cpp2::ErrorCode::E_JOB_NOT_STOPPABLE;
  }

 protected:
  folly::Future<Status> executeInternal(HostAddr&& address,
                                        std::vector<PartitionID>&& parts) override;
};

}  // namespace meta
}  // namespace nebula
#endif  // NEBULA_GRAPH_REBUILDEDGEFTJOBEXECUTOR_H
