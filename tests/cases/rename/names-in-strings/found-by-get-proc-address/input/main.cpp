#ifdef _WIN32
extern "C" __declspec(dllimport) void *__stdcall GetModuleHandleA(const char *name);
extern "C" __declspec(dllimport) void *__stdcall GetProcAddress(void *module, const char *name);
void *thisProgram() { return GetModuleHandleA(nullptr); }
#define EXPORTED __declspec(dllexport)
#define SYMBOL "?counter@@3HA"
#else
#include <dlfcn.h>
void *thisProgram() { return RTLD_DEFAULT; }
extern "C" void *GetProcAddress(void *module, const char *name) { return dlsym(module, name); }
#define EXPORTED
#define SYMBOL "counter"
#endif

EXPORTED int /*|*/counter = 5;

int main() { return GetProcAddress(thisProgram(), SYMBOL) == &counter ? 0 : 1; }
