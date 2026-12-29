#include "getCaBundlePath.h"

using namespace std;
using namespace filesystem;

string getCaBundlePath() {
    char buffer[MAX_PATH];
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    path exeDir = path(buffer).parent_path();
    return (exeDir / "ca-bundle.crt").string();
}