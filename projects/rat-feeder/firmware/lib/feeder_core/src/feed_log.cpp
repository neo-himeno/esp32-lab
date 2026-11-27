#include "feed_log.h"

namespace feeder {

const char* resultName(FeedResult r) {
  switch (r) {
    case FeedResult::Ok: return "ok";
    case FeedResult::Rejected: return "rejected";
    case FeedResult::Skipped: return "skipped";
    case FeedResult::Failed: return "failed";
  }
  return "unknown";
}

const char* reasonName(FeedReason r) {
  switch (r) {
    case FeedReason::None: return "";
    case FeedReason::DailyLimit: return "daily_limit";
    case FeedReason::MinInterval: return "min_interval";
    case FeedReason::InvalidAmount: return "invalid_amount";
    case FeedReason::Busy: return "busy";
    case FeedReason::TimeNotSynced: return "time_not_synced";
    case FeedReason::Late: return "late";
  }
  return "unknown";
}

}  // namespace feeder
