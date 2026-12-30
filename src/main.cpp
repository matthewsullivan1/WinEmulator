//#include "common/Types.h"
//#include "loader/Loader.h"
//#include "memory/MemoryManager.h"
//#include "runtime/Process.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

#include "loader/ApiSetResolver.h"
#include "loader/Loader.h"
#include "loader/LoaderTypes.h"
#include "memory/MemoryTypes.h"
#include "runtime/Module.h"
#include "runtime/Process.h"

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "gui/MemoryView.h"
#include "gui/PeView.h"


void testApiSetResolver(const emu::ApiSetResolver& resolver) {
    struct TestCase {
        std::string_view contract;
        std::string_view importer;
        bool expectSuccess;
    };

    constexpr std::array tests = {
        TestCase{"api-ms-win-core-file-l1-1-0.dll", "test.exe", true},
        TestCase{"api-ms-win-core-synch-l1-2-0.dll", "test.exe", true},
        TestCase{"api-ms-win-core-heap-l1-1-0.dll", "test.exe", true},
        TestCase{"api-ms-win-core-processthreads-l1-1-0.dll", "test.exe", true},
        TestCase{"api-ms-win-core-libraryloader-l1-2-0.dll", "test.exe", true},
        TestCase{"api-ms-win-this-contract-does-not-exist-l1-1-0.dll", "test.exe", false}
    };

    size_t passed = 0;

    for (const auto& test : tests) {
        auto result = resolver.resolve(std::string(test.contract), std::string(test.importer));
        bool success = result.has_value() == test.expectSuccess;

        std::cout << (success ? "[PASS] " : "[FAIL] ") << test.contract;

        if (result) std::cout << " -> " << *result;
        else std::cout << " -> unresolved";

        std::cout << '\n';

        if (success) ++passed;
    }

    std::cout << "\nPassed " << passed << "/" << tests.size() << " tests\n";
}


/*

ImGui::TableHeader()
ImGui::TableHeadersRow()



*/

int main(int argc, char** argv) {

    emu::Process process;
    emu::ApiSetResolver apiSets;
    emu::Loader loader(process, apiSets);
    const std::filesystem::path api = "guest/windows/system32/apisetschema.dll";

    if (!apiSets.initialize(api)) {
        std::cerr << "API set resolution failed\n";
        return 1;
    }

    LoaderStatus status = loader.loadExecutable(
        "guest/prog.exe",
        emu::LoadMode::Full
    );

    if (status != LoaderStatus::Success) {
        std::cerr << loaderStatusString(status) << '\n';
        return 1;
    }

    emu::MemoryStatus memstatus = process.initializePeb();
    if (memstatus != emu::MemoryStatus::Success) {
        std::cerr << "PEB init failed \n";
        return 1;
    }

    memstatus = process.linkModulesList();
    if (memstatus != emu::MemoryStatus::Success) {
        std::cerr << "Module list linking failed\n";
        return 1;
    }

    emu::Module* image = process.modules().mainModule();



    if (!glfwInit()){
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

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");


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










    // emu::Process p;
    // const std::filesystem::path api = "guest/windows/system32/apisetschema.dll";
    // const std::filesystem::path prog = "guest/prog.exe";

	// emu::ApiSetResolver a;
    // if (!a.initialize(api)) {
    //     return 1;
    // }


    // emu::Loader l(p, a);
    // LoaderStatus status = l.loadExecutable(prog);





	return 0;
}


/*
Load guest profile/schema
construct process
construct loader with process and guest environment
runtimeboostrap prepares process
	- request main image and ntldll mappings 
	- complete dependencies, relocations, imports
	- construct supported process/thread environment
	- finalize image protections


memory
- commit already committed page : succeeds for ordinary commitment within a valid reservation
- commit a mixed range : preserve existing pages and commit the missing pages
- decommit already reserved pages : succeeds for an otherwise valid range, those pages remain reserved
- query within an allocation : return the consective run beginning at the queried page with matching attributes
- query free address space : must be able to describe free ranges 
- explicit unaligned reservation : windows facing operation applies its address/range normalization rules




- Commit:
	- already committed : succeeds
	- mixed range of committed/reserved : preserve committed, commit reserved

- Decommit reserved pages:
	- Succeeds for the valid range of reserved pages

- Query
	- Return all pages w/ attributes, including those that are free

- Explicitly unaligned reservation ? handled by MM? 
*/