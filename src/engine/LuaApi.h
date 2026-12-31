#pragma once
#ifdef _WIN32
// Match the linked vcpkg Lua ABI, including pseudo-indices for C closures.
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#else
#include <lua/lua.hpp>
#endif
