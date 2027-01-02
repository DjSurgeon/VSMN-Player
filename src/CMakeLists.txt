# Media decoding dependency managed by Conan 2
find_package(ffmpeg REQUIRED)

# Core library definition
add_library(iptv_core STATIC
    decoder/ffmpeg_audio_decoder.cpp
    decoder/ffmpeg_decoder.cpp
    decoder/hw_accel.cpp
    decoder/internal/ffmpeg_buffers.cpp
    decoder/internal/ffmpeg_frame_extractor.cpp
    network/http_client.cpp
    network/http_init.cpp
    network/internal/http_client_impl.cpp
    network/internal/transfer_callbacks.cpp
    network/network_component.cpp
    manifest/playlist_attribute_scanner.cpp
    manifest/playlist_m3u8_parser.cpp
    manifest/internal/line_reader.cpp
    manifest/internal/playlist_line_parser.cpp
    manifest/internal/playlist_state.cpp
    manifest/internal/playlist_tag_handlers.cpp
    abr/abr_manager.cpp
    player/internal/url_resolver.cpp
    player/internal/audio_rendition_downloader.cpp
    player/internal/pipeline_demux_workers.cpp
    player/internal/pipeline_gui_bridge.cpp
    player/playback_orchestrator.cpp
    player/player_pipeline.cpp
    player/app_host.cpp
    player/stream_error_policy.cpp
    renderer/pts_frame_buffer.cpp
    renderer/opengl_renderer.cpp
    renderer/shader_program.cpp
    renderer/yuv_texture_manager.cpp
    renderer/sdl_audio_renderer.cpp
    renderer/clock_pacer.cpp
    demux/ts_demuxer.cpp
    gui/imgui_overlay.cpp
    gui/gui_layout.cpp
    gui/channel_list_panel.cpp
    gui/playback_controls_bar.cpp
    gui/playlist_url_input.cpp
    gui/channel_switch_controller.cpp
    gui/telemetry_status_bar.cpp
    gui/error_notification.cpp
    gui/ui_command_dispatcher.cpp
    gui/gui_session.cpp
    gui/m3u_channel_parser.cpp
    gui/fullscreen_overlay_controller.cpp
    gui/keyboard_shortcuts.cpp
    gui/favorites_store.cpp
    gui/config_store.cpp
    gui/loading_overlay.cpp
    gui/osd_overlay.cpp
    gui/telemetry_status_bar.cpp
)
target_include_directories(iptv_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/decoder
    ${CMAKE_CURRENT_SOURCE_DIR}/demux
    ${CMAKE_CURRENT_SOURCE_DIR}/manifest
    ${CMAKE_CURRENT_SOURCE_DIR}/network
    ${CMAKE_CURRENT_SOURCE_DIR}/player
)
target_link_libraries(iptv_core PUBLIC
    CURL::libcurl
    ffmpeg::avcodec
    ffmpeg::avformat
    ffmpeg::avutil
    ffmpeg::swresample
    OpenGL::GL
    glfw
    GLEW::GLEW
    SDL2::SDL2
    imgui_backends
    project_config
)

add_library(imgui_backends STATIC
    ${IMGUI_BINDINGS_DIR}/imgui_impl_glfw.cpp
    ${IMGUI_BINDINGS_DIR}/imgui_impl_opengl3.cpp
)
target_include_directories(imgui_backends PUBLIC ${IMGUI_BINDINGS_DIR})
target_link_libraries(imgui_backends PUBLIC imgui::imgui glfw OpenGL::GL)
target_compile_options(imgui_backends PRIVATE -w)

# Main executable
add_executable(iptv_player main.cpp)
target_link_libraries(iptv_player PRIVATE iptv_core)
#set_target_properties(iptv_core PROPERTIES CXX_CLANG_TIDY "clang-tidy;-checks=-*,bugprone-*,cert-*,clang-analyzer-*,concurrency-*,performance-*,portability-*,readability-*,-cppcoreguidelines-*")

