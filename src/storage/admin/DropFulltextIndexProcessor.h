//
// Created by l30059514 on 2024/11/7.
//

#ifndef NEBULA_GRAPH_DROPFULLTEXTINDEXPROCESSOR_H
#define NEBULA_GRAPH_DROPFULLTEXTINDEXPROCESSOR_H

#include "storage/CommonUtils.h"

namespace nebula {
namespace storage {

/**
 * @brief Processor class to clear space.
 */
class DropFulltextIndexProcessor {
 public:
  /**
   * @brief Construct a new instance of DropFulltextIndexProcessor.
   *
   * @param env Related environment variables for storage.
   * @return DropFulltextIndexProcessor* DropFulltextIndexProcessor instance.
   */
  static DropFulltextIndexProcessor* instance(StorageEnv* env) {
    return new DropFulltextIndexProcessor(env);
  }

  /**
   * @brief Entry point to clear space.
   *
   * @param req Request for clearing space.
   */
  void process(const cpp2::DropFulltextIndexReq& req);

  folly::Future<cpp2::DropFulltextIndexResp> getFuture() {
    return promise_.getFuture();
  }

 private:
  explicit DropFulltextIndexProcessor(StorageEnv* env) : env_(env) {}

  void onFinished();

  StorageEnv* env_{nullptr};  // Related environment variables for storage.
  folly::Promise<cpp2::DropFulltextIndexResp> promise_;
  cpp2::DropFulltextIndexResp resp_;
};

}  // namespace storage
}  // namespace nebula

#endif  // NEBULA_GRAPH_DROPFULLTEXTINDEXPROCESSOR_H
