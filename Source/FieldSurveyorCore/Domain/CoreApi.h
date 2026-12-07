#pragma once

// Marks what FieldSurveyorCore exports to the other modules. Unreal builds each module as its
// own shared library with hidden symbols and defines FIELDSURVEYORCORE_API (DLLEXPORT here,
// DLLIMPORT in dependents); the standalone CMake build defines nothing, so the macro is empty.
#ifdef FIELDSURVEYORCORE_API
#define FS_CORE_API FIELDSURVEYORCORE_API
#ifdef _MSC_VER
// C4251/C4275: exported classes hold std members or derive from header-only interfaces. Unreal
// disables both in its own headers, which pure code does not include.
#pragma warning(disable : 4251 4275)
#endif
#else
#define FS_CORE_API
#endif

// DLLEXPORT and DLLIMPORT come from Unreal's platform headers, which pure code never includes.
// These are token-for-token Unreal's own definitions, so either may be seen first.
#ifndef DLLEXPORT
#if defined(_MSC_VER)
#define DLLEXPORT __declspec(dllexport)
#define DLLIMPORT __declspec(dllimport)
#else
#define DLLEXPORT __attribute__((visibility("default")))
#define DLLIMPORT __attribute__((visibility("default")))
#endif
#endif
