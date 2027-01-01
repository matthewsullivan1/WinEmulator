cmake_minimum_required(VERSION 3.20)
project(MyProject LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# GLFW
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)

add_subdirectory(external/glfw)

find_package(OpenGL REQUIRED)

# Dear ImGui
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui)

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp

    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(imgui PUBLIC
    glfw
    OpenGL::GL
)

if(APPLE OR WIN32)
    target_sources(imgui PRIVATE src/gui/ImGuiDebug.cpp)
    target_include_directories(imgui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/gui)
    target_compile_definitions(imgui PUBLIC IMGUI_USER_CONFIG="ImGuiConfig.h")
endif()

add_library(emu_core STATIC
    src/common/Diagnostics.cpp
    src/common/Diagnostics.h
    src/pe/PeTypes.h
    src/memory/GuestMemory.cpp
    src/memory/MemoryManager.cpp
    
    src/pe/PEFile.cpp
    src/pe/MappedPe.cpp

    src/loader/ApiSetResolver.cpp
    src/loader/Loader.cpp

    src/runtime/Process.cpp
    src/runtime/Thread.cpp
    src/runtime/ModuleManager.cpp
    src/runtime/RuntimeBootstrap.cpp

    src/loader/LoaderTypes.h
    src/memory/MemoryConst.h
    src/memory/MemoryError.h
    src/memory/MemoryTypes.h
    src/memory/MemoryUtils.h
    src/runtime/CpuContext.h
    src/runtime/ThreadTypes.h
    src/environment/GuestEnvironment.h
    src/environment/GuestEnvironment.cpp
    src/environment/GuestFileSystem.h
    src/environment/GuestFileSystem.cpp
    src/environment/FileSystemTypes.h
    src/runtime/BootstrapTypes.h
    src/windows/ApiSetStructs.h
    src/windows/LoaderStructs.h
    src/windows/NtTypes.h
    src/windows/PeStructs.h
    src/windows/ProcessStructs.h
    src/windows/ThreadStructs.h
    src/windows/WinTypes.h
    src/runtime/ProcessTypes.h
)

target_include_directories(emu_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/external/utfcpp/source
)

target_compile_features(emu_core PUBLIC cxx_std_23)

if(MSVC)
    # UTFCPP uses __cplusplus to select its std::u16string overloads.
    target_compile_options(emu_core PRIVATE /Zc:__cplusplus)
endif()

add_executable(WinEmulator
    src/main.cpp
    src/gui/MemoryView.cpp
    src/gui/PeView.cpp
)

if(CMAKE_GENERATOR MATCHES "Visual Studio")
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT WinEmulator)
    # Guest image paths are relative to the repository root.
    set_property(TARGET WinEmulator PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

target_include_directories(WinEmulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui_club/imgui_memory_editor
)

target_link_libraries(WinEmulator PRIVATE
    emu_core
    imgui
)

if(APPLE)
    target_compile_definitions(imgui PUBLIC
        GL_SILENCE_DEPRECATION
    )
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(emu_tests tests/RuntimeTests.cpp)
    target_link_libraries(emu_tests PRIVATE emu_core)

    add_test(NAME memory COMMAND emu_tests memory)
    add_test(NAME bootstrap COMMAND emu_tests bootstrap)
    add_test(NAME windows_guest COMMAND emu_tests guest "${CMAKE_CURRENT_SOURCE_DIR}/guest")
    set_tests_properties(windows_guest PROPERTIES SKIP_RETURN_CODE 77)
endif()
