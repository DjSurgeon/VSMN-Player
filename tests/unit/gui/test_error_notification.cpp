#include <gtest/gtest.h>

#include <limits>

#include "iptv/gui/error_notification.hpp"

namespace iptv::gui {

TEST(ErrorNotificationTest, NewErrorShowsToastAndInitializesTimer) {
  PlayerState player;
  player.last_error = "HTTP 403";
  ErrorNotificationState notif;
  syncErrorNotification(player, notif);
  EXPECT_TRUE(notif.visible);
  EXPECT_EQ(notif.active_message, "HTTP 403");
  EXPECT_FLOAT_EQ(notif.remaining_sec, notif.auto_dismiss_sec);
}

TEST(ErrorNotificationTest, DismissSuppressesSameErrorUntilNewErrorArrives) {
  PlayerState player;
  player.last_error = "HTTP 403";
  ErrorNotificationState notif;
  syncErrorNotification(player, notif);
  dismissErrorNotification(notif);
  EXPECT_FALSE(notif.visible);
  syncErrorNotification(player, notif);
  EXPECT_FALSE(notif.visible);
  player.last_error = "HTTP 500";
  syncErrorNotification(player, notif);
  EXPECT_TRUE(notif.visible);
  EXPECT_EQ(notif.active_message, "HTTP 500");
  EXPECT_FLOAT_EQ(notif.remaining_sec, notif.auto_dismiss_sec);
}

TEST(ErrorNotificationTest, TickAutoDismissesAndIgnoresNonPositiveOrNanDelta) {
  PlayerState player;
  player.last_error = "Timeout";
  ErrorNotificationState notif;
  syncErrorNotification(player, notif);
  tickErrorNotification(notif, 0.0f);
  EXPECT_TRUE(notif.visible);
  EXPECT_FLOAT_EQ(notif.remaining_sec, 5.0f);
  tickErrorNotification(notif, -1.5f);
  EXPECT_TRUE(notif.visible);
  EXPECT_FLOAT_EQ(notif.remaining_sec, 5.0f);
  tickErrorNotification(notif, std::numeric_limits<float>::quiet_NaN());
  EXPECT_TRUE(notif.visible);
  EXPECT_FLOAT_EQ(notif.remaining_sec, 5.0f);
  tickErrorNotification(notif, 2.0f);
  EXPECT_TRUE(notif.visible);
  EXPECT_FLOAT_EQ(notif.remaining_sec, 3.0f);
  tickErrorNotification(notif, 3.5f);
  EXPECT_FALSE(notif.visible);
  EXPECT_FLOAT_EQ(notif.remaining_sec, 0.0f);
}

TEST(ErrorNotificationTest, ClearingPlayerErrorResetsDeduplicationState) {
  PlayerState player;
  player.last_error = "DNS failure";
  ErrorNotificationState notif;
  syncErrorNotification(player, notif);
  dismissErrorNotification(notif);
  EXPECT_FALSE(notif.visible);
  player.last_error.reset();
  syncErrorNotification(player, notif);
  EXPECT_FALSE(notif.visible);
  EXPECT_TRUE(notif.last_seen_error.empty());
  player.last_error = "DNS failure";
  syncErrorNotification(player, notif);
  EXPECT_TRUE(notif.visible);
  EXPECT_EQ(notif.active_message, "DNS failure");
}

}  // namespace iptv::gui
