//
// Created by l30059514 on 2024/10/12.
//

#ifndef NEBULA_GRAPH_QUERYFTINDEXPROCESSOR_H
#define NEBULA_GRAPH_QUERYFTINDEXPROCESSOR_H
#include "common/base/Base.h"
#include "storage/exec/StoragePlan.h"
#include "storage/query/QueryBaseProcessor.h"

class QueryFtIndexProcessor {};
namespace nebula {
namespace storage {

extern ProcessorCounters kQueryFtIndexCounters;

/**
 * @brief Processor to get properties.
 *
 */
class QueryFtIndexProcessor : public QueryBaseProcessor<cpp2::QueryFtIndexRequest, cpp2::QueryFtIndexResponse> {
 public:
  /**
   * @brief Construct instance of GetPropProcessor
   *
   * @param env Related environment variables for storage.
   * @param counters Statistic counter pointer for getting properties.
   * @param executor Expected executor for this processor, running directly if nullptr.
   * @return GetPropProcessor* Constructed instance.
   */
  static QueryFtIndexProcessor* instance(StorageEnv* env,
                                    const ProcessorCounters* counters = &kQueryFtIndexCounters,
                                    folly::Executor* executor = nullptr) {
    return new QueryFtIndexProcessor(env, counters, executor);
  }

  /**
   * @brief Entry point of getting properties.
   *
   * @param req Request for getting properties.
   */
  void process(const cpp2::QueryFtIndexRequest& req) override;

  /**
   * @brief Logic part of getting properties.
   *
   * @param req Request for getting properties.
   */
  void doProcess(const cpp2::QueryFtIndexRequest& req);

  nebula::cpp2::ErrorCode checkAndBuildContexts(const cpp2::QueryFtIndexRequest& req) override;
 protected:
  QueryFtIndexProcessor(StorageEnv* env, const ProcessorCounters* counters, folly::Executor* executor)
      : QueryBaseProcessor<cpp2::QueryFtIndexRequest, cpp2::QueryFtIndexResponse>(env, counters, executor) {}

 private:

  void onProcessFinished() override;

  nebula::cpp2::ErrorCode checkRequest(const cpp2::QueryFtIndexRequest& req);



  folly::Future<std::pair<nebula::cpp2::ErrorCode, PartitionID>> runInExecutor(
      RuntimeContext* context,
      nebula::DataSet* result,
      PartitionID partId,
      const std::vector<nebula::Row>& rows);

 private:
  std::vector<RuntimeContext> contexts_;
  std::vector<nebula::DataSet> results_;
  bool isEdge_ = false;  // true for edge, false for tag
  std::size_t limit_{std::numeric_limits<std::size_t>::max()};
};

}  // namespace storage
}  // namespace nebula
#endif  // NEBULA_GRAPH_QUERYFTINDEXPROCESSOR_H
