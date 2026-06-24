// All game data lives on the SD card mounted at /sdcard.

#include "paths.h"
#include <cstring>
#include <sys/stat.h>
#include <errno.h>

PathsClass Paths;

const char* PathsClass::Program_Path()
{
    if (ProgramPath.empty())
        ProgramPath = "/sdcard";
    return ProgramPath.c_str();
}

const char* PathsClass::Data_Path()
{
    if (DataPath.empty())
        DataPath = "/sdcard";
    return DataPath.c_str();
}

const char* PathsClass::User_Path()
{
    if (UserPath.empty())
        UserPath = "/sdcard";
    return UserPath.c_str();
}

bool PathsClass::Create_Directory(const char* path)
{
    if (!path) return true;
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return true;
    return false;
}

bool PathsClass::Is_Absolute(const char* path)
{
    return path && path[0] == '/';
}

std::string PathsClass::Concatenate_Paths(const char* p1, const char* p2)
{
    return std::string(p1) + SEP + p2;
}

std::string PathsClass::Get_Filename(const char* path)
{
    const char* slash = strrchr(path, '/');
    return slash ? std::string(slash + 1) : std::string(path);
}

void PathsClass::Init(const char* /*suffix*/, const char* /*ini*/,
                      const char* /*data*/, const char* /*cmd*/)
{
    // Everything is hardcoded to /sdcard; nothing to configure.
}
