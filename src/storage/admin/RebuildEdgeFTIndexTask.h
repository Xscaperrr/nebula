//
// Created by l30059514 on 2024/11/4.
//

#ifndef NEBULA_GRAPH_REBUILDEDGEFTINDEXTASK_H
#define NEBULA_GRAPH_REBUILDEDGEFTINDEXTASK_H

#include "common/meta/IndexManager.h"
#include "interface/gen-cpp2/storage_types.h"
#include "kvstore/KVEngine.h"
#include "kvstore/NebulaStore.h"
#include "storage/admin/AdminTask.h"

using nebula::meta::FTIndexMap;

namespace nebula {
namespace storage {
using FTMAP = std::unordered_map<SchemaID, std::unordered_map<string, SearchEngine*>>;
/**
 * @brief Task class to rebuild FT index.
 *
 */
class RebuildEdgeFTIndexTask : public AdminTask {
 public:
  RebuildEdgeFTIndexTask(StorageEnv* env, TaskContext&& ctx) : AdminTask(env, std::move(ctx)) {}

  bool check() override;

  /**
   * @brief Generate subtasks for rebuilding FT index.
   *
   * @return ErrorOr<nebula::cpp2::ErrorCode, std::vector<AdminSubTask>>
   */
  ErrorOr<nebula::cpp2::ErrorCode, std::vector<AdminSubTask>> genSubTasks() override;

 protected:
  nebula::cpp2::ErrorCode buildFTIndexGlobal(GraphSpaceID space,
                                             PartitionID part,
                                             const FTIndexMap& ftIndexes,
                                             const FTMAP& ftMap);
};

}  // namespace storage
}  // namespace nebula

#endif  // NEBULA_GRAPH_REBUILDEDGEFTINDEXTASK_H
