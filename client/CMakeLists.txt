cmake_minimum_required(VERSION 3.20)

project(MaidWhisperClient LANGUAGES CXX RC)

set(MAIDWHISPER_VERSION "1.0.0-beta.1")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if(NOT WIN32)
    message(FATAL_ERROR "MaidWhisper client core hotkey/clipboard capture currently targets Windows only.")
endif()

set(MAIDWHISPER_QT_ROOT "" CACHE PATH "Qt root path, for example C:/Qt/6.9.0/msvc2022_64")
if(MAIDWHISPER_QT_ROOT)
    list(PREPEND CMAKE_PREFIX_PATH "${MAIDWHISPER_QT_ROOT}")
endif()

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Widgets Network)

include(CTest)

set(CMAKE_AUTOUIC_SEARCH_PATHS
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/ui"
)

add_executable(MaidWhisperClient
    src/main.cpp
    src/app/reading/reading_backend_preflight_coordinator.cpp
    src/app/reading/reading_backend_preflight_coordinator.h
    src/app/reading/reading_flow_coordinator.cpp
    src/app/reading/reading_flow_coordinator.h
    src/app/reading/reading_import_coordinator.cpp
    src/app/reading/reading_import_coordinator.h
    src/app/reading/reading_text_preprocess_coordinator.cpp
    src/app/reading/reading_text_preprocess_coordinator.h
    src/app/reading/reading_text_preprocess_policy.cpp
    src/app/reading/reading_text_preprocess_policy.h
    src/app/settings/settings_apply_coordinator.cpp
    src/app/settings/settings_apply_coordinator.h
    src/app/status/app_status_bindings.cpp
    src/app/status/app_status_bindings.h
    src/app/reading/reading_restart_planner.cpp
    src/app/reading/reading_restart_planner.h
    src/app/reading/reading_selection_coordinator.cpp
    src/app/reading/reading_selection_coordinator.h
    src/app/reading/reading_session_controller.cpp
    src/app/reading/reading_session_controller.h
    src/app/reading/reading_session_factory.cpp
    src/app/reading/reading_session_factory.h
    src/app/pipeline/reading_pipeline_context.h
    src/app/pipeline/pipeline_runner.cpp
    src/app/pipeline/pipeline_runner.h
    src/app/pipeline/pipeline_stage_interface.h
    src/app/pipeline/session_build_stage.cpp
    src/app/pipeline/session_build_stage.h
    src/app/pipeline/text_normalize_stage.cpp
    src/app/pipeline/text_normalize_stage.h
    src/app/pipeline/text_segment_stage.cpp
    src/app/pipeline/text_segment_stage.h
    src/core/clipboard/clipboard_reader.cpp
    src/core/config/build_config.h
    src/core/config/runtime_paths.cpp
    src/core/config/runtime_paths.h
    src/core/hotkey/hotkey_manager.cpp
    src/core/input/input_simulator.cpp
    src/core/input/selected_text_capture.cpp
    src/domain/backend/backend_status.h
    src/domain/model/model_library.h
    src/domain/reading/reading_restart.h
    src/domain/reading/reading_session.h
    src/domain/settings/settings_data.h
    src/domain/status/app_status.h
    src/domain/tts/tts_request.h
    src/gui/controls/FloatControlPanel.cpp
    src/gui/controls/FloatControlPanel.h
    src/gui/lyrics/LyricsWidget.cpp
    src/gui/lyrics/LyricsWidget.h
    src/gui/settings/AppLogListModel.cpp
    src/gui/settings/AppLogListModel.h
    src/gui/settings/SettingsWindow.cpp
    src/gui/settings/SettingsWindow.h
    src/gui/tray/system_tray_controller.cpp
    src/gui/tray/system_tray_controller.h
    src/gui/window/window_z_order.cpp
    src/gui/window/window_z_order.h
    src/parser/text/text_segmenter.cpp
    src/parser/text/text_segmenter.h
    src/parser/text/text_language_scorer.cpp
    src/parser/text/text_language_scorer.h
    src/parser/text/segmentation_mode_registry.cpp
    src/parser/text/segmentation_mode_registry.h
    src/services/backend/backend_health_checker.cpp
    src/services/backend/backend_health_checker.h
    src/services/backend/backend_model_validator.cpp
    src/services/backend/backend_model_validator.h
    src/services/backend/backend_server_process_manager.cpp
    src/services/backend/backend_server_process_manager.h
    src/services/backend/gpt_sovits_lifecycle_policy.cpp
    src/services/backend/gpt_sovits_lifecycle_policy.h
    src/services/backend/gpt_sovits_process_manager.cpp
    src/services/backend/gpt_sovits_process_manager.h
    src/services/llm/prompt_repository.cpp
    src/services/llm/prompt_repository.h
    src/services/llm/persona_creativity_repository.cpp
    src/services/llm/persona_creativity_repository.h
    src/services/llm/llm_provider_repository.cpp
    src/services/llm/llm_provider_repository.h
    src/services/llm/llm_text_preprocessor.cpp
    src/services/llm/llm_text_preprocessor.h
    src/services/playback/audio_playback_interface.h
    src/services/playback/mock_audio_playback_service.cpp
    src/services/playback/mock_audio_playback_service.h
    src/services/playback/win_audio_playback_service.cpp
    src/services/playback/win_audio_playback_service.h
    src/services/tts/mock_tts_client.cpp
    src/services/tts/mock_tts_client.h
    src/services/tts/http_tts_client.cpp
    src/services/tts/http_tts_client.h
    src/services/tts/tts_http_contract.cpp
    src/services/tts/tts_http_contract.h
    src/services/model/model_library_repository.cpp
    src/services/model/model_library_repository.h
    src/services/reading/segment_audio_cache.cpp
    src/services/reading/segment_audio_cache.h
    src/services/reading/segment_duration_estimator.cpp
    src/services/reading/segment_duration_estimator.h
    src/services/reading/segment_playlist.cpp
    src/services/reading/segment_playlist.h
    src/services/reading/segment_scheduler.cpp
    src/services/reading/segment_scheduler.h
    src/services/settings/settings_repository.cpp
    src/services/settings/settings_repository.h
    src/services/settings/llm_credential_repository.cpp
    src/services/settings/llm_credential_repository.h
    src/services/storage/audio_cache_manager.cpp
    src/services/storage/audio_cache_manager.h
    src/services/status/app_status_center.cpp
    src/services/status/app_status_center.h
    src/services/system/application_restart_service.cpp
    src/services/system/application_restart_service.h
    src/services/system/application_translator.cpp
    src/services/system/application_translator.h
    src/services/system/github_release_update_checker.cpp
    src/services/system/github_release_update_checker.h
    src/services/system/windows_startup_manager.cpp
    src/services/system/windows_startup_manager.h
    src/services/tts/tts_client_interface.h
    resources/ui/FloatControlPanel.ui
    resources/ui/SettingsWindow.ui
    resources/ui/LyricsWidget.ui
    resources/maidwhisper_resources.qrc
    resources/windows/MaidWhisperClient.rc
)

target_include_directories(MaidWhisperClient PRIVATE
    src
)

target_compile_definitions(MaidWhisperClient PRIVATE
    MAIDWHISPER_VERSION=\"${MAIDWHISPER_VERSION}\"
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    $<$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>:MAIDWHISPER_SHIPPING>
    $<$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>:QT_NO_DEBUG_OUTPUT>
)

target_compile_options(MaidWhisperClient PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)

target_link_libraries(MaidWhisperClient PRIVATE
    Qt6::Widgets
    Qt6::Network
    user32
    ole32
    uuid
    winmm
    Advapi32
)

set_target_properties(MaidWhisperClient PROPERTIES
    WIN32_EXECUTABLE TRUE
)

if(BUILD_TESTING)
    add_executable(MaidWhisperCoreTests
        tests/maidwhisper_core_tests.cpp
        src/app/reading/reading_restart_planner.cpp
        src/app/reading/reading_restart_planner.h
        src/app/reading/reading_selection_coordinator.cpp
        src/app/reading/reading_selection_coordinator.h
        src/app/reading/reading_text_preprocess_policy.cpp
        src/app/reading/reading_text_preprocess_policy.h
        src/core/config/runtime_paths.cpp
        src/core/config/runtime_paths.h
        src/domain/reading/reading_restart.h
        src/domain/reading/reading_session.h
        src/domain/tts/tts_request.h
        src/parser/text/text_language_scorer.cpp
        src/parser/text/text_language_scorer.h
        src/parser/text/text_segmenter.cpp
        src/parser/text/text_segmenter.h
        src/services/model/model_library_repository.cpp
        src/services/model/model_library_repository.h
        src/services/reading/segment_duration_estimator.cpp
        src/services/reading/segment_duration_estimator.h
        src/services/backend/gpt_sovits_lifecycle_policy.cpp
        src/services/backend/gpt_sovits_lifecycle_policy.h
        src/services/settings/llm_credential_repository.cpp
        src/services/settings/llm_credential_repository.h
        src/services/settings/settings_repository.cpp
        src/services/settings/settings_repository.h
        src/services/tts/tts_http_contract.cpp
        src/services/tts/tts_http_contract.h
    )

    target_include_directories(MaidWhisperCoreTests PRIVATE
        src
    )

    target_compile_options(MaidWhisperCoreTests PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
    )

    target_link_libraries(MaidWhisperCoreTests PRIVATE
        Qt6::Core
        Advapi32
    )

    add_test(NAME MaidWhisperCoreTests COMMAND MaidWhisperCoreTests)
endif()
