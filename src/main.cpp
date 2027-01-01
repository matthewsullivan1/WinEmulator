#include <iostream>

#include "common/Diagnostics.h"
#include "environment/GuestEnvironment.h"
#include "loader/Loader.h"
#include "runtime/Module.h"
#include "runtime/Process.h"
#include "runtime/RuntimeBootstrap.h"
#include "runtime/ProcessTypes.h"

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "gui/MemoryView.h"
#include "gui/PeView.h"

int main() {

    emu::GuestEnvironment environment;

    if (auto init = environment.initialize("guest"); !init) {
        std::cerr << "Guest environment initialization failed at " << emu::describe(init.error()) << '\n';
        return 1;
    }

    emu::ProcessCreateInfo info{
        .executablePath = u"C:\\prog.exe",
        .commandLine = u"\"C:\\prog.exe\" --verbose",
        .currentDirectory = u"C:\\",
        .environment = {
            u"PATH=C:\\Windows\\System32;C:\\Windows",
            u"SystemDrive=C:",
            u"SystemRoot=C:\\Windows",
            u"TEMP=C:\\Windows\\Temp",
            u"TMP=C:\\Windows\\Temp",
            u"USERNAME=User",
            u"WINDIR=C:\\Windows"
        }
    };

    emu::Process process(1000);
    emu::Loader loader(process, environment);
    emu::RuntimeBootstrap runtime(process, loader);

    auto result = runtime.initialize(uR"(C:\prog.exe)", info);

    if (!result) {
        std::cerr << "Runtime initialization failed at " << emu::describe(result.error()) << '\n';
        return 1;
    }

    emu::Module* image = process.modules().mainModule();

    glfwSetErrorCallback([](int code, const char* message) {
        std::cerr << "GLFW error " << code << " - " << message << '\n';
    });
    if (!glfwInit()) {
        return 1;
    }
    // Configure OpenGL context
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE,
                   GLFW_OPENGL_CORE_PROFILE);

    #ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    #endif

    GLFWwindow* window = glfwCreateWindow(
        1280, 720, "My Project", nullptr, nullptr
    );

    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // Initialize ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.FontSizeBase = 18.0f;
    style.ScaleAllSizes(1.25f);

    const bool platformReady = ImGui_ImplGlfw_InitForOpenGL(window, true);
    if (!platformReady || !ImGui_ImplOpenGL3_Init("#version 150")) {
        std::cerr << (platformReady ? "ImGui OpenGL initialization failed\n" : "ImGui GLFW initialization failed\n");
        if (platformReady) ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    gui::MemoryView memoryView(process.memory());
    gui::PeView peView(process.memory(), process.modules());
    peView.setModule(image);
    memoryView.goToAddress(image->baseAddress);

    bool showMemory = true;
    bool showImageInfo = false;
    bool showPeInfo = false;
    bool showDemo = false;

    // Main loop
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        bool dockInspectors = false;
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("View")) {
                ImGui::MenuItem("Guest Memory", nullptr, &showMemory);
                ImGui::MenuItem("PE View", nullptr, &showPeInfo);
                ImGui::MenuItem("Image Info", nullptr, &showImageInfo);
                ImGui::MenuItem("Dear ImGui Demo", nullptr, &showDemo);
                ImGui::Separator();
                dockInspectors = ImGui::MenuItem("Dock open inspectors", nullptr, false, showMemory || showPeInfo || showImageInfo);
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }

        // Keep the dockspace alive even when all panels are closed.
        const ImGuiID dockspace = ImGui::DockSpaceOverViewport();
        const ImGuiCond dockWhen = dockInspectors ? ImGuiCond_Always : ImGuiCond_FirstUseEver;

        if (showPeInfo) {
            ImGui::SetNextWindowDockID(dockspace, dockWhen);
            if (auto address = peView.draw(&showPeInfo)) {
                memoryView.goToAddress(*address);
                showMemory = true;
                ImGui::SetNextWindowFocus();
            }
        }

        if (showMemory) {
            ImGui::SetNextWindowDockID(dockspace, dockWhen);
            memoryView.draw(&showMemory);
        }

        if (showImageInfo) {
            ImGui::SetNextWindowDockID(dockspace, dockWhen);
            if (ImGui::Begin("Image Info", &showImageInfo)) {
                ImGui::TextUnformatted(image->name.c_str());
                ImGui::Separator();
                ImGui::Text("Image base    0x%016llX", static_cast<unsigned long long>(image->baseAddress));
                ImGui::Text("Entry point   0x%016llX", static_cast<unsigned long long>(image->entryPoint));
                ImGui::Text("Image size    %zu bytes", image->sizeOfImage);
            }
            ImGui::End();
        }

        if (showDemo)
            ImGui::ShowDemoWindow(&showDemo);

        ImGui::Render();

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);

        glViewport(0, 0, width, height);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(
            ImGui::GetDrawData()
        );

        glfwSwapBuffers(window);
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
