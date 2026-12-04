cmake_minimum_required(VERSION 3.25)

if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
endif()

project(WTHR-Engine LANGUAGES C CXX)

# Set C++ standard for the whole project
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/MP)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(CMAKE_C_COMPILER_LAUNCHER "")
  set(CMAKE_CXX_COMPILER_LAUNCHER "")

  # Debug: EditAndContinue | RelWithDebInfo/MinSizeRel: ProgramDatabase | Release: none
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
    "$<$<CONFIG:Debug>:EditAndContinue>$<$<AND:$<NOT:$<CONFIG:Debug>>,$<NOT:$<CONFIG:Release>>>:ProgramDatabase>"
  )

  # Release optimizations and avoid generating PDBs where supported
  add_compile_options($<$<CONFIG:Release>:/O2>)
  add_compile_options($<$<CONFIG:Release>:/Ob2>)
  add_link_options($<$<CONFIG:Release>:/DEBUG:NONE>)
endif()

# Asio Setup
find_package(Threads REQUIRED)

add_library(vendor_asio INTERFACE)
target_include_directories(vendor_asio INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/asio/include
)
target_link_libraries(vendor_asio INTERFACE Threads::Threads)
target_compile_definitions(vendor_asio INTERFACE
    ASIO_STANDALONE
    WIN32_LEAN_AND_MEAN
    _WIN32_WINNT=0x0A00
)

# Vendor libraries
add_subdirectory(vendor/glfw)
add_subdirectory(vendor/glm)
add_subdirectory(vendor/spdlog)
add_subdirectory(vendor/entt)
add_subdirectory(vendor/json)
add_subdirectory(vendor/assimp)
add_subdirectory(vendor/Catch2)
add_subdirectory(vendor/sol2)
add_subdirectory(vendor/miniaudio)

# Glad
add_library(glad STATIC vendor/glad/src/src/glad.c)
target_include_directories(glad PUBLIC vendor/glad/src/include)

# ImGui
set(IMGUI_SRC
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_glfw.cpp
    vendor/imgui/backends/imgui_impl_opengl3.cpp
    vendor/imgui/misc/cpp/imgui_stdlib.cpp
)
add_library(imgui ${IMGUI_SRC})
target_include_directories(imgui PUBLIC vendor/imgui vendor/imgui/backends)
target_link_libraries(imgui PUBLIC glfw)

# ImGuizmo
add_library(ImGuizmo vendor/ImGuizmo/ImGuizmo.cpp)
target_include_directories(ImGuizmo PUBLIC vendor/ImGuizmo vendor/imgui)
target_link_libraries(ImGuizmo PUBLIC imgui glm)

# Engine modules
add_subdirectory(WTHR)
add_subdirectory(Physics)
add_subdirectory(Editor)
add_subdirectory(Runtime)

if(TARGET WTHR-Engine)
  target_compile_definitions(WTHR-Engine PRIVATE
    $<$<CONFIG:Debug>:DEBUG_MODE>
    $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:RELEASE_MODE>
    $<$<CONFIG:Dist>:DISTRIBUTION_BUILD>
  )
endif()

# Tests target
option(WTHR_BUILD_TESTS "Build WTHR Engine Unit Tests" ON)

if(WTHR_BUILD_TESTS)
  enable_testing()

  file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "Tests/*.cpp")

  add_executable(WTHR_Tests ${TEST_SOURCES})

  target_link_libraries(WTHR_Tests PRIVATE
    Catch2::Catch2WithMain
    WTHR
    glad
    glfw
  )

  add_test(NAME EngineUnitTests COMMAND WTHR_Tests)
endif()