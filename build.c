// ============================================================================
// build.c — Nob build for this repo (core + SDL3 backend + embedded Lua)
// ----------------------------------------------------------------------------
// Commands:
//   cc build.c -o nob
//   ./nob                -> build (release)
//   ./nob debug          -> build (debug)
//   ./nob run            -> build + run (default script)
//   ./nob run <path>     -> build + run with lua script path (passed to exe)
//   ./nob clean          -> remove build outputs
//
// Layout (tree -L3):
//   examples/host_sdl3_lua.c         (main entry)
//   core/*.c                         (runtime core)
//   dependencies/sdl3/bgi_sdl3.c
//   dependencies/lua/bgi_lua.c
//   thirdparty/lua/src/*.c           (embedded Lua)
//
// SDL3 link flags:
//   uses pkg-config if available, else sdl3-config
// ============================================================================

#define NOB_IMPLEMENTATION
#include "thirdparty/nob.h"

#include <stdio.h>
#include <string.h>

static bool path_exists(const char* path) {
  // Nob's nob_file_exists() returns true for both files and directories.
  return nob_file_exists(path) != 0;
}

int main(int argc, char** argv) {
  NOB_GO_REBUILD_URSELF(argc, argv);

  bool debug = false;
  bool run_after = false;
  bool clean = false;

  const char* run_script = NULL;

  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "debug") == 0) debug = true;
    else if (strcmp(argv[i], "run") == 0) {
      run_after = true;
      // Optional script path comes after "run"
      if (i + 1 < argc && argv[i + 1][0] != '-') {
        run_script = argv[i + 1];
      }
    }
    else if (strcmp(argv[i], "clean") == 0) clean = true;
  }

  const char* build_dir = "build";
  nob_mkdir_if_not_exists(build_dir);

  const char* out_bin = debug ? "build/bgi_runtime_dbg" : "build/bgi_runtime";

  if (clean) {
    nob_delete_file(out_bin);
    nob_log(NOB_INFO, "CLEAN: %s", out_bin);
    return 0;
  }

  // --- Sanity checks ---------------------------------------------------------
  if (!path_exists("examples/host_sdl3_lua.c")) {
    nob_log(NOB_ERROR, "Missing examples/host_sdl3_lua.c");
    return 1;
  }
  if (!path_exists("core/bgi_runtime.c")) {
    nob_log(NOB_ERROR, "Missing core/bgi_runtime.c");
    return 1;
  }
  if (!path_exists("core/control.c")) {
    nob_log(NOB_ERROR, "Missing core/control.c");
    return 1;
  }
  if (!path_exists("core/aniobj.c")) {
    nob_log(NOB_ERROR, "Missing core/aniobj.c");
    return 1;
  }
  if (!path_exists("core/objlist.c")) {
    nob_log(NOB_ERROR, "Missing core/objlist.c");
    return 1;
  }
  if (!path_exists("dependencies/sdl3/bgi_sdl3.c")) {
    nob_log(NOB_ERROR, "Missing dependencies/sdl3/bgi_sdl3.c");
    return 1;
  }
  if (!path_exists("dependencies/lua/bgi_lua.c")) {
    nob_log(NOB_ERROR, "Missing dependencies/lua/bgi_lua.c");
    return 1;
  }
  if (!path_exists("thirdparty/lua/src")) {
    nob_log(NOB_ERROR, "Missing thirdparty/lua/src (embedded Lua sources)");
    return 1;
  }

  // --- Build command ---------------------------------------------------------
  const char* opt = debug ? "-O0 -g" : "-O2";

  // Build include flags (only include dirs that exist)
  char incs[2048];
  incs[0] = 0;

  if (path_exists("."))                  strncat(incs, " -I.", sizeof(incs) - strlen(incs) - 1);
  if (path_exists("core"))               strncat(incs, " -Icore", sizeof(incs) - strlen(incs) - 1);
  if (path_exists("examples"))           strncat(incs, " -Iexamples", sizeof(incs) - strlen(incs) - 1);
  if (path_exists("dependencies/sdl3"))  strncat(incs, " -Idependencies/sdl3", sizeof(incs) - strlen(incs) - 1);
  if (path_exists("dependencies/lua"))   strncat(incs, " -Idependencies/lua", sizeof(incs) - strlen(incs) - 1);
  if (path_exists("thirdparty/lua/src")) strncat(incs, " -Ithirdparty/lua/src", sizeof(incs) - strlen(incs) - 1);

  // SDL3 flags (pkg-config preferred, fallback to sdl3-config)
  const char* sdl_flags =
    "$(pkg-config --cflags --libs sdl3 2>/dev/null || sdl3-config --cflags --libs)";

  // Embedded Lua sources (exclude lua.c and luac.c which define mains)
  const char* lua_sources =
    "$(find thirdparty/lua/src -maxdepth 1 -name '*.c' ! -name 'lua.c' ! -name 'luac.c' | tr '\n' ' ')";

  // Default script if user runs: ./nob run   (no path)
  const char* default_script = "examples/scripts/ego_example.lua";

  char cmdline[8192];
  snprintf(cmdline, sizeof(cmdline),
           "cc -std=c11 -Wall -Wextra %s%s "
           "examples/host_sdl3_lua.c "
           "core/bgi_runtime.c core/control.c core/aniobj.c core/objlist.c "
           "dependencies/sdl3/bgi_sdl3.c "
           "dependencies/lua/bgi_lua.c "
           "%s "
           "-o %s %s",
           opt, incs,
           lua_sources,
           out_bin,
           sdl_flags);

  nob_log(NOB_INFO, "BUILD: %s", out_bin);
  nob_log(NOB_INFO, "CMD: sh -lc '%s'", cmdline);

  {
    Nob_Cmd c = {0};
    nob_cmd_append(&c, "sh");
    nob_cmd_append(&c, "-lc");
    nob_cmd_append(&c, cmdline);
    if (!nob_cmd_run_sync(c)) return 1;
  }

  if (run_after) {
    Nob_Cmd r = {0};
    nob_cmd_append(&r, out_bin);

    // If user didn't pass a script, run the default example.
    if (run_script && run_script[0]) {
      nob_cmd_append(&r, run_script);
    } else {
      nob_cmd_append(&r, default_script);
    }

    if (!nob_cmd_run_sync(r)) return 1;
  }

  return 0;
}
