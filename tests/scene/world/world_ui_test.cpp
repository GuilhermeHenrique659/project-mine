#include <gtest/gtest.h>

#include "scene/world/world_ui.hpp"

using scene::world::WorldUi;

TEST(WorldUi, TogglingPauseOpensAndClosesThePause) {
    // Given
    WorldUi ui;
    const bool paused_at_start = ui.is_paused();

    // When
    ui.toggle_pause();
    const bool paused_after_first = ui.is_paused();
    ui.toggle_pause();

    // Then
    EXPECT_FALSE(paused_at_start);
    EXPECT_TRUE(paused_after_first);
    EXPECT_FALSE(ui.is_paused());
}

TEST(WorldUi, PausingAndOpeningThePlayerMenuStopTheWork) {
    // Given
    int stops = 0;
    WorldUi ui([&stops] { ++stops; });

    // When
    ui.toggle_player_menu();
    ui.toggle_pause();

    // Then
    EXPECT_EQ(stops, 2);
}

TEST(WorldUi, TogglingThePlayerMenuOpensAndClosesIt) {
    // Given
    WorldUi ui;

    // When
    ui.toggle_player_menu();
    const bool open_after_first = ui.is_player_menu_open();
    ui.toggle_player_menu();

    // Then
    EXPECT_TRUE(open_after_first);
    EXPECT_FALSE(ui.is_player_menu_open());
}

TEST(WorldUi, NoPanelOpensWhilePaused) {
    // Given
    WorldUi ui;
    ui.toggle_pause();

    // When
    ui.toggle_player_menu();
    ui.toggle_build_bar();
    ui.toggle_dev_tools();
    ui.toggle_map();

    // Then
    EXPECT_FALSE(ui.is_player_menu_open());
    EXPECT_FALSE(ui.is_build_bar_open());
    EXPECT_FALSE(ui.is_dev_tools_open());
    EXPECT_FALSE(ui.is_map_open());
}

TEST(WorldUi, BuildBarOpensAndClosesWhenToggled) {
    // Given
    WorldUi ui;

    // When
    ui.toggle_build_bar();
    const bool open_after_first = ui.is_build_bar_open();
    ui.toggle_build_bar();

    // Then
    EXPECT_TRUE(open_after_first);
    EXPECT_FALSE(ui.is_build_bar_open());
}

TEST(WorldUi, DevToolsToggleOpenAndClosed) {
    // Given
    WorldUi ui;
    ui.toggle_dev_tools();
    const bool opened = ui.is_dev_tools_open();

    // When
    ui.toggle_dev_tools();

    // Then
    EXPECT_TRUE(opened);
    EXPECT_FALSE(ui.is_dev_tools_open());
}

TEST(WorldUi, CancelClosesTheTransferThenThePlayerMenuThenTheDevToolsBeforePausing) {
    // Given
    WorldUi ui;
    ui.toggle_dev_tools();
    ui.toggle_player_menu();
    ui.open_transfer(7);

    // When: one panel per cancel, topmost first
    ui.cancel();
    const bool transfer_open_after_first = ui.transfer_target() != 0;
    const bool menu_open_after_first = ui.is_player_menu_open();
    ui.cancel();
    const bool menu_open_after_second = ui.is_player_menu_open();
    const bool dev_tools_open_after_second = ui.is_dev_tools_open();
    ui.cancel();

    // Then
    EXPECT_FALSE(transfer_open_after_first);
    EXPECT_TRUE(menu_open_after_first);
    EXPECT_FALSE(menu_open_after_second);
    EXPECT_TRUE(dev_tools_open_after_second);
    EXPECT_FALSE(ui.is_dev_tools_open());
    EXPECT_FALSE(ui.is_paused());
}

TEST(WorldUi, CancelClosesTheMapBeforeTheDevTools) {
    // Given
    WorldUi ui;
    ui.toggle_dev_tools();
    ui.toggle_map();

    // When
    ui.cancel();

    // Then
    EXPECT_FALSE(ui.is_map_open());
    EXPECT_TRUE(ui.is_dev_tools_open());
    EXPECT_FALSE(ui.is_paused());
}

TEST(WorldUi, TheOpenMapTakesTheWheel) {
    // Given
    WorldUi ui;

    // When
    ui.toggle_map();

    // Then
    EXPECT_FALSE(ui.wheel_reaches_world());
}

TEST(WorldUi, CancelTogglesThePauseWhenNothingIsOpen) {
    // Given
    WorldUi ui;

    // When
    ui.cancel();
    const bool paused_after_first = ui.is_paused();
    ui.cancel();

    // Then
    EXPECT_TRUE(paused_after_first);
    EXPECT_FALSE(ui.is_paused());
}

TEST(WorldUi, TheDevToolsTakeTheWheelButLeaveClicksToTheWorld) {
    // Given
    WorldUi ui;

    // When
    ui.toggle_dev_tools();

    // Then
    EXPECT_FALSE(ui.wheel_reaches_world());
    EXPECT_TRUE(ui.pointer_reaches_world());
}

TEST(WorldUi, AnOpenTransferOrPlayerMenuTakesTheWheelAndTheClicks) {
    // Given
    WorldUi transfer;
    WorldUi menu;

    // When
    transfer.open_transfer(3);
    menu.toggle_player_menu();

    // Then
    EXPECT_FALSE(transfer.wheel_reaches_world());
    EXPECT_FALSE(transfer.pointer_reaches_world());
    EXPECT_FALSE(menu.wheel_reaches_world());
    EXPECT_FALSE(menu.pointer_reaches_world());
}
