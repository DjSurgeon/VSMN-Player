# Testing configuration

# Tests will be added in Week 1-2
# Placeholder for GTest integration

# Example when we add GTest:
# find_package(GTest REQUIRED)
# add_executable(run_tests network/test_http_client.cpp)
# target_link_libraries(run_tests GTest::GTest GTest::Main)
# add_test(NAME AllTests COMMAND run_tests)
find_package(httplib REQUIRED)
add_executable(unit_tests
    unit/test_sanity.cpp
    unit/demux/test_ts_demuxer.cpp
    unit/demux/test_ts_demuxer_fuzz.cpp
    unit/gui/test_gui_state.cpp
    unit/gui/test_imgui_overlay.cpp
    unit/gui/test_gui_layout.cpp
    unit/gui/test_channel_list_panel.cpp
    unit/gui/test_playback_controls_bar.cpp
    unit/gui/test_playlist_url_input.cpp
    unit/gui/test_channel_switch_controller.cpp
    unit/gui/test_telemetry_status_bar.cpp
    unit/gui/test_error_notification.cpp
    unit/gui/test_gui_invariants.cpp
    unit/gui/test_ui_command_dispatcher.cpp
    unit/gui/test_m3u_channel_parser.cpp
    unit/gui/test_fullscreen_overlay_controller.cpp
    unit/gui/test_keyboard_shortcuts.cpp
    unit/gui/test_favorites_store.cpp
    unit/gui/test_config_store.cpp
    unit/gui/test_persistence_resilience.cpp
    unit/gui/test_gui_ux_invariants_e2e.cpp
    unit/gui/test_loading_overlay.cpp
    unit/gui/test_osd_overlay.cpp
    unit/player/test_app_host.cpp
    unit/network/test_http_response.cpp
    unit/network/test_retry_policy.cpp
    unit/network/test_i_http_client.cpp
    unit/network/test_http_client_advanced.cpp
    unit/network/test_http_client_errors.cpp
    unit/network/test_http_client_errors.cpp
    unit/manifest/test_playlist_parse_result.cpp
    unit/manifest/test_playlist_attribute_scanner.cpp
    unit/manifest/test_playlist_m3u8_parser.cpp
    unit/manifest/test_playlist_edge_cases.cpp
    unit/concurrency/concurrent_queue_fixture.cpp
    unit/concurrency/test_concurrent_queue.cpp
    unit/concurrency/test_concurrent_queue_cancellation.cpp
    unit/concurrency/test_concurrent_queue_stress.cpp
    unit/demux/test_ts_demuxer.cpp
    unit/demux/test_ts_demuxer_fuzz.cpp
    unit/decoder/mpeg4_source.cpp
    unit/decoder/aac_source.cpp
    unit/decoder/test_ffmpeg_audio_decoder.cpp
    unit/decoder/test_ffmpeg_decoder.cpp
    unit/decoder/test_hw_accel.cpp
    unit/decoder/test_pts_ordering.cpp
    unit/decoder/test_ffmpeg_frame_extractor.cpp
    unit/decoder/test_ffmpeg_frame_extractor.cpp
    unit/decoder/test_decoder_frame.cpp
    unit/decoder/test_decoder_codec_info.cpp
    unit/abr/test_abr_manager.cpp
    unit/network/test_network_component.cpp
    unit/player/test_playback_orchestrator.cpp
    unit/player/test_stream_error_policy.cpp
    unit/player/test_app_host_deep.cpp
    unit/player/test_player_components_deep.cpp
    unit/renderer/test_pts_frame_buffer.cpp
    unit/renderer/test_renderer_dependencies.cpp
    unit/renderer/test_opengl_renderer.cpp
    unit/renderer/test_shader_program.cpp
    unit/renderer/test_yuv_texture_manager.cpp
    unit/renderer/test_nv12_upload.cpp
    unit/renderer/test_hot_path_lockfree_tsan.cpp
    unit/renderer/test_sdl_audio_renderer.cpp
    unit/renderer/test_audio_ring_buffer.cpp
    unit/renderer/test_audio_video_sync_stress.cpp
    unit/renderer/test_clock_pacer.cpp
)
target_include_directories(unit_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/unit
    # The frame extractor is an internal helper, so its own test reaches into the decoder module.
    ${PROJECT_SOURCE_DIR}/src/decoder
)
target_link_libraries(unit_tests PRIVATE GTest::gmock GTest::gtest_main iptv_core project_config httplib::httplib)

add_executable(integration_tests
    integration/network_subsystem_fixture.cpp
    integration/test_network_subsystem.cpp
    integration/test_network_metrics.cpp
    integration/test_pipeline_integration.cpp
    integration/test_hls_live_mock_server.cpp
    integration/test_pipeline_rss.cpp
    integration/test_channel_switch_stress.cpp
    integration/test_ux_controls_regression.cpp
    integration/test_stream_drop_recovery.cpp
    integration/test_memory_rss_soak.cpp
    integration/test_network_http_matrix.cpp
)
target_include_directories(integration_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(integration_tests PRIVATE GTest::gmock GTest::gtest_main iptv_core project_config httplib::httplib)

include(GoogleTest)
gtest_discover_tests(unit_tests)
gtest_discover_tests(integration_tests)

if(ENABLE_STRESS_TESTS)
    add_executable(stress_tests
        stress/network/test_network_stress.cpp
        stress/player/chaos_manifest.cpp
        stress/player/chaos_planning.cpp
        stress/player/chaos_transport.cpp
        stress/player/test_orchestrator_chaos.cpp
        stress/decoder/decoder_stress_test.cpp
    )
    target_link_libraries(stress_tests PRIVATE GTest::gmock GTest::gtest_main iptv_core project_config httplib::httplib)
    target_include_directories(stress_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/stress
    )
    gtest_discover_tests(stress_tests)
endif()
