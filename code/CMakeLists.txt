cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
endif()
project(CGFinalProject LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(EXTERNAL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external)

# ---------------- GLFW (built from source, Debug + Release) ----------------
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(${EXTERNAL_DIR}/glfw EXCLUDE_FROM_ALL)

# ---------------- GLAD ----------------
add_library(glad STATIC ${EXTERNAL_DIR}/glad/src/glad.c)
target_include_directories(glad PUBLIC ${EXTERNAL_DIR}/glad/include)

# ---------------- GLM (header only) ----------------
add_library(glm INTERFACE)
target_include_directories(glm INTERFACE ${EXTERNAL_DIR}/glm)
target_compile_definitions(glm INTERFACE GLM_ENABLE_EXPERIMENTAL)

# ---------------- stb (header only) ----------------
add_library(stb INTERFACE)
target_include_directories(stb INTERFACE ${EXTERNAL_DIR}/stb)

# ---------------- Dear ImGui (GLFW + OpenGL3 backends) ----------------
set(IMGUI_DIR ${EXTERNAL_DIR}/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw)

# ---------------- Assimp (prebuilt by tools/build_assimp.ps1) ----------------
set(assimp_DIR ${EXTERNAL_DIR}/assimp/lib/cmake/assimp-5.4)
find_package(assimp 5.4 CONFIG REQUIRED)

set_target_properties(glad glm stb imgui glfw PROPERTIES FOLDER external)

# ---------------- Application ----------------
file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
file(GLOB_RECURSE APP_SHADERS CONFIGURE_DEPENDS shaders/*)
add_executable(CGFinalProject ${APP_SOURCES} ${APP_SHADERS})
target_include_directories(CGFinalProject PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "src" FILES ${APP_SOURCES})
source_group("shaders" FILES ${APP_SHADERS})
target_link_libraries(CGFinalProject PRIVATE glfw glad glm stb imgui assimp::assimp opengl32 imm32)
if(MSVC)
    target_compile_options(CGFinalProject PRIVATE /utf-8 /W3 /MP)
    target_compile_definitions(CGFinalProject PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT CGFinalProject)
    set_target_properties(CGFinalProject PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:CGFinalProject>")
endif()

# Copy runtime DLLs (assimp), shaders and resources next to the executable.
add_custom_command(TARGET CGFinalProject POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:CGFinalProject> $<TARGET_FILE_DIR:CGFinalProject>
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:CGFinalProject>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/resources $<TARGET_FILE_DIR:CGFinalProject>/resources
    COMMAND_EXPAND_LISTS)

# Standalone GPU and navigation checks. Keep test mains out of src and release.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(VerifyModule5 EXCLUDE_FROM_ALL tests/verify_module5.cpp src/fx/CourtyardWeather.cpp)
    target_include_directories(VerifyModule5 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(VerifyModule5 PRIVATE glfw glad glm opengl32)
    if(MSVC)
        target_compile_options(VerifyModule5 PRIVATE /utf-8 /W3)
        target_compile_definitions(VerifyModule5 PRIVATE NOMINMAX)
    endif()
    enable_testing()
    add_test(NAME module5 COMMAND VerifyModule5 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
