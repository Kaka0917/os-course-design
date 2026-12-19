#include <windows.h>
#include <shellapi.h>

#include <cwchar>
#include <string>

#include "GuiApp.h"

#pragma comment(lib, "shell32.lib")

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();

    bool demoMode = false;
    bool memoryTab = false;
    bool memoryDemo = false;
    bool fileTab = false;
    bool threadTab = false;
    bool deadlockDemo = false;
    std::wstring screenshotPath;

    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (arguments) {
        for (int index = 1; index < argumentCount; ++index) {
            if (wcscmp(arguments[index], L"--demo") == 0) {
                demoMode = true;
            } else if (wcscmp(arguments[index], L"--memory") == 0) {
                memoryTab = true;
            } else if (wcscmp(arguments[index], L"--memory-demo") == 0) {
                memoryTab = true;
                memoryDemo = true;
            } else if (wcscmp(arguments[index], L"--files") == 0) {
                fileTab = true;
            } else if (wcscmp(arguments[index], L"--threads") == 0) {
                threadTab = true;
            } else if (wcscmp(arguments[index], L"--deadlock-demo") == 0) {
                deadlockDemo = true;
            } else if (wcscmp(arguments[index], L"--screenshot") == 0 &&
                       index + 1 < argumentCount) {
                screenshotPath = arguments[++index];
            }
        }
        LocalFree(arguments);
    }

    const int result =
        osim::gui::GuiApp::run(instance, SW_SHOWNORMAL, demoMode, screenshotPath,
                               memoryTab, memoryDemo, fileTab, threadTab,
                               deadlockDemo);
    return result;
}
