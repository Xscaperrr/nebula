// Copyright (c) 2022 vesoft inc. All rights reserved.
//
// This source code is licensed under Apache 2.0 License.

#include "graph/executor/query/FulltextIndexScanExecutor.h"

#include "common/datatypes/DataSet.h"
#include "common/datatypes/Edge.h"
#include "graph/planner/plan/Query.h"
#include "graph/util/Constants.h"
#include "graph/util/FTIndexUtils.h"
#include "graph/service/GraphFlags.h"
using nebula::storage::StorageClient;
using nebula::storage::StorageRpcResponse;
using nebula::storage::cpp2::QueryFtIndexResponse;

namespace nebula::graph {

folly::Future<Status> FulltextIndexScanExecutor::execute() {
  if (FLAGS_enable_builtin_fulltextsearh){
    LOG(INFO) <<"Using builtin FulltextSearchEngine" ;
    StorageClient *storageClient = qctx_->getStorageClient();
    auto* ftIndexScan = asNode<FulltextIndexScan>(node());
    auto tsExpr =ftIndexScan->searchExpression();
    auto arg = tsExpr->arg();
    auto index = arg->index();
    auto query = arg->query();
    int64_t offset = ftIndexScan->getValidOffset();
    auto limit = ftIndexScan->limit();
    if (limit > std::numeric_limits<int32_t>::max()) {
      limit = std::numeric_limits<int32_t>::max();
    }
    StorageClient::CommonRequestParam param(qctx_->rctx()->session()->space().id,
                                            qctx()->rctx()->session()->id(),
                                            qctx()->plan()->id(),
                                            qctx()->plan()->isProfileEnabled());
    auto ret =storageClient->queryFtIndex(param,index,query,limit).via(runner()).thenValue([this](StorageRpcResponse<QueryFtIndexResponse> &&rpcResp) {
      //       MemoryTrackerVerified
      memory::MemoryCheckGuard guard;
      addStats(rpcResp);
      return handleResp(std::move(rpcResp));
    });
    return  ret ;
  }
  auto esAdapterResult = FTIndexUtils::getESAdapter(qctx_->getMetaClient());
  if (!esAdapterResult.ok()) {
//    LOG(INFO) <<"Using builtin FulltextSearchEngine" ;
//    StorageClient *storageClient = qctx_->getStorageClient();
//    auto* ftIndexScan = asNode<FulltextIndexScan>(node());
//    auto tsExpr =ftIndexScan->searchExpression();
//    auto arg = tsExpr->arg();
//    auto index = arg->index();
//    auto query = arg->query();
//    int64_t offset = ftIndexScan->getValidOffset();
//    auto limit = ftIndexScan->limit();
//    if (limit > std::numeric_limits<int32_t>::max()) {
//      limit = std::numeric_limits<int32_t>::max();
//    }
//    StorageClient::CommonRequestParam param(qctx_->rctx()->session()->space().id,
//                                            qctx()->rctx()->session()->id(),
//                                            qctx()->plan()->id(),
//                                            qctx()->plan()->isProfileEnabled());
//    auto ret =storageClient->queryFtIndex(param,index,query,limit).via(runner()).thenValue([this](StorageRpcResponse<QueryFtIndexResponse> &&rpcResp) {
////       MemoryTrackerVerified
//      memory::MemoryCheckGuard guard;
//      addStats(rpcResp);
//      return handleResp(std::move(rpcResp));
//    });
//    return  ret ;
    return esAdapterResult.status();
  }
  esAdapter_ = std::move(esAdapterResult).value();
  auto* ftIndexScan = asNode<FulltextIndexScan>(node());
  auto esQueryResult = accessFulltextIndex(ftIndexScan->searchExpression());
  if (!esQueryResult.ok()) {
    LOG(INFO) <<"Using builtin FulltextSearchEngine" ;
    StorageClient *storageClient = qctx_->getStorageClient();
    auto tsExpr =ftIndexScan->searchExpression();
    auto arg = tsExpr->arg();
    auto index = arg->index();
    auto query = arg->query();
    auto limit = ftIndexScan->limit();
    if (limit > std::numeric_limits<int32_t>::max()) {
      limit = std::numeric_limits<int32_t>::max();
    }
    StorageClient::CommonRequestParam param(qctx_->rctx()->session()->space().id,
                                            qctx()->rctx()->session()->id(),
                                            qctx()->plan()->id(),
                                            qctx()->plan()->isProfileEnabled());
    auto ret =storageClient->queryFtIndex(param,index,query,limit).via(runner()).thenValue([this](StorageRpcResponse<QueryFtIndexResponse> &&rpcResp) {
      //       MemoryTrackerVerified
      memory::MemoryCheckGuard guard;
      addStats(rpcResp);
      return handleResp(std::move(rpcResp));
    });
    return  ret ;
    LOG(ERROR) << esQueryResult.status().message();
    return esQueryResult.status();
  }
  auto esResultValue = std::move(esQueryResult).value();
  const auto& space = qctx()->rctx()->session()->space();
  if (!isIntVidType(space)) {
    if (ftIndexScan->isEdge()) {
      DataSet edges({"id", kScore});
      for (auto& item : esResultValue.items) {
        Edge edge;
        edge.src = item.src;
        edge.dst = item.dst;
        edge.ranking = item.rank;
        edge.type = ftIndexScan->schemaId();
        edges.emplace_back(Row({std::move(edge), item.score}));
      }
      finish(ResultBuilder().value(Value(std::move(edges))).iter(Iterator::Kind::kProp).build());
    } else {
      DataSet vertices({"id", kScore});
      for (auto& item : esResultValue.items) {
        vertices.emplace_back(Row({item.vid, item.score}));
      }
      finish(ResultBuilder().value(Value(std::move(vertices))).iter(Iterator::Kind::kProp).build());
    }
  } else {
    if (ftIndexScan->isEdge()) {
      DataSet edges({"id", kScore});
      for (auto& item : esResultValue.items) {
        Edge edge;
        edge.src = std::stol(item.src);
        edge.dst = std::stol(item.dst);
        edge.ranking = item.rank;
        edge.type = ftIndexScan->schemaId();
        edges.emplace_back(Row({std::move(edge), item.score}));
      }
      finish(ResultBuilder().value(Value(std::move(edges))).iter(Iterator::Kind::kProp).build());
    } else {
      DataSet vertices({"id", kScore});
      for (auto& item : esResultValue.items) {
        std::string vidStr = item.vid;
        int64_t vid = std::stol(vidStr);
        vertices.emplace_back(Row({vid, item.score}));
      }
      finish(ResultBuilder().value(Value(std::move(vertices))).iter(Iterator::Kind::kProp).build());
    }
  }
  return Status::OK();
}

StatusOr<plugin::ESQueryResult> FulltextIndexScanExecutor::accessFulltextIndex(
    TextSearchExpression* tsExpr) {
  std::function<StatusOr<nebula::plugin::ESQueryResult>()> execFunc;
  plugin::ESAdapter& esAdapter = esAdapter_;
  auto* ftIndexScan = asNode<FulltextIndexScan>(node());
  switch (tsExpr->kind()) {
    case Expression::Kind::kESQUERY: {
      auto arg = tsExpr->arg();
      auto index = arg->index();
      auto query = arg->query();
      int64_t offset = ftIndexScan->getValidOffset();
      auto limit = ftIndexScan->limit();
      if (limit > std::numeric_limits<int32_t>::max()) {
        limit = std::numeric_limits<int32_t>::max();
      }
      int64_t count = limit - offset;
      if (count == 0) {
        return plugin::ESQueryResult();
      }
      execFunc = [=, &esAdapter]() { return esAdapter.queryString(index, query, offset, count); };
      break;
    }
    default: {
      return Status::SemanticError("text search expression error");
    }
  }

  return execFunc();
}


Status FulltextIndexScanExecutor::handleResp(storage::StorageRpcResponse<QueryFtIndexResponse> &&rpcResp) {
  auto completeness = handleCompleteness(rpcResp, FLAGS_accept_partial_success);
  if (!completeness.ok()) {
    return std::move(completeness).status();
  }
  auto state = std::move(completeness).value();
  nebula::DataSet v({"id", kScore});
  for (auto &resp : rpcResp.responses()) {
    if (resp.props_ref().has_value()) {
      nebula::DataSet &data = *resp.props_ref();
//      if (v.colNames.empty()) {
//        v.colNames = data.colNames;
//      }
      v.rows.insert(v.rows.end(), data.rows.begin(), data.rows.end());
    } else {
      state = Result::State::kPartialSuccess;
    }
  }
  return finish(
      ResultBuilder().value(std::move(v)).iter(Iterator::Kind::kProp).state(state).build());
}

}  // namespace nebula::graph
