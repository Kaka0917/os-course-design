#include "Kernel.h"
#include "Shell.h"

#ifdef _WIN32
#include <windows.h>
#endif

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    osim::Config config;
    osim::Kernel kernel(config);
    osim::Shell shell(kernel);
    shell.runShell();
    return 0;
}
