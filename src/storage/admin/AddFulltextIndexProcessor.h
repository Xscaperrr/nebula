//
// Created by l30059514 on 2024/11/7.
//

#ifndef NEBULA_GRAPH_ADDFULLTEXTINDEXPROCESSOR_H
#define NEBULA_GRAPH_ADDFULLTEXTINDEXPROCESSOR_H

#include "storage/CommonUtils.h"

namespace nebula {
namespace storage {

/**
 * @brief Processor class to clear space.
 */
class AddFulltextIndexProcessor {
 public:
  /**
   * @brief Construct a new instance of AddFulltextIndexProcessor.
   *
   * @param env Related environment variables for storage.
   * @return AddFulltextIndexProcessor* AddFulltextIndexProcessor instance.
   */
  static AddFulltextIndexProcessor* instance(StorageEnv* env) {
    return new AddFulltextIndexProcessor(env);
  }

  /**
   * @brief Entry point to clear space.
   *
   * @param req Request for clearing space.
   */
  void process(const cpp2::AddFulltextIndexReq& req);

  folly::Future<cpp2::AddFulltextIndexResp> getFuture() {
    return promise_.getFuture();
  }

 private:
  explicit AddFulltextIndexProcessor(StorageEnv* env) : env_(env) {}

  void onFinished();

  StorageEnv* env_{nullptr};  // Related environment variables for storage.
  folly::Promise<cpp2::AddFulltextIndexResp> promise_;
  cpp2::AddFulltextIndexResp resp_;
};

}  // namespace storage
}  // namespace nebula

#endif  // NEBULA_GRAPH_ADDFULLTEXTINDEXPROCESSOR_H
