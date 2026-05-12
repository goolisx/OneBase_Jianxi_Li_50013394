#include "onebase/execution/executors/aggregation_executor.h"
#include "onebase/common/exception.h"

namespace onebase {



AggregationExecutor::AggregationExecutor(ExecutorContext *exec_ctx, const AggregationPlanNode *plan,
                                          std::unique_ptr<AbstractExecutor> child_executor)
    : AbstractExecutor(exec_ctx), plan_(plan), child_executor_(std::move(child_executor)) {}

void AggregationExecutor::Init() {
  // TODO(student): Initialize child and build aggregation hash table
  // - Scan all tuples from child
  // - Group by group_by expressions
  // - Compute aggregates (COUNT, SUM, MIN, MAX) per group

  child_executor_->Init();
  result_tuples_.clear();
  cursor_ = 0;
  auto sch = child_executor_->GetOutputSchema();
  std::vector<Value> agg_vals;
  std::vector<bool> inits;
  struct State{
    std::vector<Value> g_vals;
    std::vector<Value> agg_vals;
    std::vector<bool> inits;
  };

  std::unordered_map<std::string, State> ht;
  Tuple tuple;
  RID rid;
  while(child_executor_->Next(&tuple, &rid)){
    std::vector<Value> g_vals;
    std::string key;
    for (auto &expr :plan_->GetGroupBys()){
      auto val = expr->Evaluate(&tuple, &sch);
      key += val.ToString();
      key.push_back('|');
      g_vals.push_back(val);
    }
    auto &state = ht[key];
    if(state.agg_vals.empty()){
      state.g_vals = g_vals;
      state.agg_vals.resize(plan_->GetAggregateTypes().size(), Value(TypeId::INTEGER, 0));
      state.inits.resize(plan_->GetAggregateTypes().size(), false);

    }
    size_t i= 0;
    while(i < plan_->GetAggregateTypes().size()){
      auto agg_type = plan_->GetAggregateTypes()[i];
      Value in;
      if( agg_type == AggregationType::CountStarAggregate) in = Value(TypeId::INTEGER, 1);
      else in = plan_->GetAggregates()[i]->Evaluate(&tuple, &sch);

      if(agg_type == AggregationType::CountAggregate || 
        agg_type == AggregationType::CountStarAggregate) {
          state.agg_vals[i] = Value(TypeId::INTEGER, state.agg_vals[i].GetAsInteger()+ 1); 
          state.inits[i] = true;}
      else if(agg_type == AggregationType::SumAggregate){
        if( state.inits[i]){   state.agg_vals[i] = state.agg_vals[i].Add(in); }
        else {state.agg_vals[i] = in;}
        state.inits[i] = true;

      }
      else if(agg_type == AggregationType::MinAggregate){
        if( !state.inits[i] ||
        in.CompareLessThan(state.agg_vals[i]).GetAsBoolean()){   state.agg_vals[i] = in; }
        
        state.inits[i] = true;

      }
      else if(agg_type == AggregationType::MaxAggregate){
        if( !state.inits[i] ||
        in.CompareGreaterThan(state.agg_vals[i]).GetAsBoolean()){   state.agg_vals[i] = in; }
        state.inits[i] = true;

      }
      i += 1;
    }

  }
  if ( ht.empty()&& plan_->GetGroupBys().empty()){
    std::vector<Value> vals;
    vals.reserve(plan_->GetAggregateTypes().size());
    for( auto agg_type: plan_->GetAggregateTypes()){
      if(agg_type == AggregationType::CountStarAggregate|| agg_type== AggregationType::CountAggregate){ vals.emplace_back(TypeId::INTEGER, 0);}
      else{vals.emplace_back(TypeId::INTEGER);}
    }
    result_tuples_.emplace_back(std::move(vals));
    return;
  }

  for ( auto &[g_key, state] : ht){
    auto vals = state.g_vals;
    vals.insert(vals.end(), state.agg_vals.begin(), state.agg_vals.end());
    result_tuples_.emplace_back(std::move(vals));
  } 
  return ;
}

auto AggregationExecutor::Next(Tuple *tuple, RID *rid) -> bool {
  // TODO(student): Return next aggregation result
  if(cursor_>= result_tuples_.size()) return false;
  if(tuple != nullptr)*tuple= result_tuples_[cursor_];
  cursor_ += 1;
  return true;
}

}  // namespace onebase
