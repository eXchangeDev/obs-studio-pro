find_package(nlohmann_json 3.11 REQUIRED)

function(add_obs_pro_session_test target source)
  add_executable(${target})
  target_sources(
    ${target}
    PRIVATE
      ${source}
      ../../frontend/utility/MultitrackConfigProvider.cpp
      ../../frontend/utility/OutputRoute.cpp
      ../../frontend/utility/PlatformSession.cpp
  )
  target_include_directories(${target} PRIVATE ../../frontend)
  target_link_libraries(${target} PRIVATE OBS::libobs nlohmann_json::nlohmann_json)
  add_test(NAME ${target} COMMAND ${target})

  set(test_runtime_directory "$<TARGET_FILE_DIR:OBS::libobs>")
  if(OS_WINDOWS)
    set(test_runtime_directory "${OBS_OUTPUT_DIR}/$<CONFIG>/${OBS_EXECUTABLE_DESTINATION}")
  endif()

  set_tests_properties(
    ${target}
    PROPERTIES
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${test_runtime_directory}"
      WORKING_DIRECTORY "${test_runtime_directory}"
      TIMEOUT 30
  )
  set_target_properties(${target} PROPERTIES FOLDER "tests and examples")
endfunction()

function(add_obs_pro_libobs_test target source)
  add_executable(${target})
  target_sources(${target} PRIVATE ${source})
  target_include_directories(${target} PRIVATE ../../libobs)
  target_link_libraries(${target} PRIVATE OBS::libobs)
  add_test(NAME ${target} COMMAND ${target})

  set(test_runtime_directory "$<TARGET_FILE_DIR:OBS::libobs>")
  if(OS_WINDOWS)
    set(test_runtime_directory "${OBS_OUTPUT_DIR}/$<CONFIG>/${OBS_EXECUTABLE_DESTINATION}")
  endif()

  set_tests_properties(
    ${target}
    PROPERTIES
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${test_runtime_directory}"
      WORKING_DIRECTORY "${test_runtime_directory}"
      TIMEOUT 30
  )
  set_target_properties(${target} PROPERTIES FOLDER "tests and examples")
endfunction()

add_obs_pro_session_test(obs-pro-platform-session-model-test PlatformSessionModelTest.cpp)
add_obs_pro_session_test(obs-pro-platform-session-lifecycle-test PlatformSessionLifecycleTest.cpp)
add_obs_pro_session_test(obs-pro-output-route-runtime-state-test OutputRouteRuntimeStateTest.cpp)
add_obs_pro_libobs_test(obs-pro-canvas-persistence-test CanvasPersistenceTest.cpp)
add_obs_pro_libobs_test(obs-pro-primary-service-settings-test PrimaryServiceSettingsTest.cpp)

# --- RC guardrail: native settings UI control contract ----------------------
# Asserts the settings .ui file still exposes the same native control
# object-names as upstream OBS master (service, streamKeyWidget, outputMode,
# advOutEncoder, baseResolution, fpsType, etc.). If any is missing, the
# native save/load pipeline breaks silently. The .ui file path is passed via
# the OBS_PRO_UI_FILE environment variable (set by CTest).
if(ENABLE_FRONTEND)
  add_obs_pro_libobs_test(obs-pro-native-settings-contract-test NativeSettingsContractTest.cpp)
  set_tests_properties(
    obs-pro-native-settings-contract-test
    PROPERTIES
      ENVIRONMENT_MODIFICATION
        "OBS_PRO_UI_FILE=path_list_prepend:${CMAKE_SOURCE_DIR}/frontend/forms/OBSBasicSettings.ui"
  )
endif()

# --- RC guardrail: obs-outputs.so must load and expose MP4/MOV --------------
# Fails at test time if the HEVC symbol contract is broken, the plugin would
# not dlopen (RTLD_NOW), or the MP4/MOV output ids are absent from the binary.
# This is the guard against the silent MP4 regression
# (missing obs_parse_hevc_packet -> obs-outputs.so fails to load at runtime).
if(ENABLE_FRONTEND AND ENABLE_HEVC AND NOT OS_APPLE)
  add_test(
    NAME obs-pro-obs-outputs-mp4-guard
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/check-obs-outputs-outputs.sh
  )
  # The runtime directory is the rundir root (containing bin/, lib/, share/).
  # OBS_OUTPUT_DIR is the build root for the rundir tree; the layout is
  # <build>/rundir/<Config>/{bin,lib,share}.
  if(DEFINED OBS_OUTPUT_DIR)
    set(_obs_pro_rt "${OBS_OUTPUT_DIR}/$<CONFIG>")
  else()
    # Fallback: the default Linux layout (build/rundir/Release).
    set(_obs_pro_rt "${CMAKE_BINARY_DIR}/rundir/Release")
  endif()
  set_tests_properties(
    obs-pro-obs-outputs-mp4-guard
    PROPERTIES
      ENVIRONMENT_MODIFICATION "OBS_PRO_RUNTIME_DIR=path_list_prepend:${_obs_pro_rt}"
      TIMEOUT 60
  )
endif()
