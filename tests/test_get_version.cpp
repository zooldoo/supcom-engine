// GetVersion answers Moho's engine version in every state (GetEngineVersion:
// 1.6 and 6 in the Steam exe), which retail's main menu shows, and takes no
// argument.

#include <catch2/catch_test_macros.hpp>

#include "blueprints/blueprint_store.hpp"
#include "lua/engine_bindings.hpp"
#include "lua/lua_state.hpp"
#include "lua/moho_bindings.hpp"
#include "lua/sim_bindings.hpp"
#include "sim/sim_state.hpp"

#include <string>
#include <utility>
#include <vector>

extern "C" {
#include <lua.h>
}

namespace {

std::string global_string(osc::lua::LuaState& state, const char* name) {
    lua_getglobal(state.raw(), name);
    const char* s = lua_tostring(state.raw(), -1);
    std::string out = s ? s : "";
    lua_pop(state.raw(), 1);
    return out;
}

} // namespace

TEST_CASE("GetVersion answers Moho's engine version in the UI and sim states", "[lua][version]") {
    osc::lua::LuaState ui;
    osc::lua::register_blueprint_bindings(ui);
    REQUIRE(ui.do_string("version = GetVersion()").ok());
    CHECK(global_string(ui, "version") == "1.6.6");

    osc::lua::LuaState sim_lua;
    osc::blueprints::BlueprintStore store{sim_lua.raw()};
    osc::sim::SimState sim{sim_lua.raw(), &store};
    osc::lua::register_blueprint_bindings(sim_lua);
    osc::lua::register_moho_bindings(sim_lua, sim);
    osc::lua::register_sim_bindings(sim_lua, sim);
    REQUIRE(sim_lua.do_string("version = GetVersion()").ok());
    CHECK(global_string(sim_lua, "version") == "1.6.6");
}

TEST_CASE("GetVersion takes no argument, as Moho's", "[lua][version]") {
    osc::lua::LuaState ui;
    osc::lua::register_blueprint_bindings(ui);
    REQUIRE(ui.do_string("ok, message = pcall(GetVersion, 1)").ok());
    lua_getglobal(ui.raw(), "ok");
    CHECK(lua_toboolean(ui.raw(), -1) == 0);
    lua_pop(ui.raw(), 1);
    CHECK(
        global_string(ui, "message").find("GetVersion() -> string\n  expected 0 args, but got 1") !=
        std::string::npos);
}

namespace {

/// `expression` as the state's tostring writes its values, a space between them, or its error.
std::string answer(osc::lua::LuaState& state, const std::string& expression) {
    const auto r = state.do_string("local got = {" + expression +
                                   "}\n"
                                   "out = ''\n"
                                   "for i, value in ipairs(got) do\n"
                                   "    out = out .. (i > 1 and ' ' or '') .. tostring(value)\n"
                                   "end");
    return r.ok() ? global_string(state, "out") : r.error().message;
}

using Cases = std::vector<std::pair<std::string, std::string>>;

void check_answers(const std::string& function, const Cases& cases) {
    osc::lua::LuaState state;
    osc::lua::register_blueprint_bindings(state);
    for (const auto& [args, want] : cases) {
        const std::string call = function + "(" + args + ")";
        INFO(call);
        CHECK(answer(state, call) == want);
    }
}

void check_errors(const Cases& cases) {
    osc::lua::LuaState state;
    osc::lua::register_blueprint_bindings(state);
    for (const auto& [call, want] : cases) {
        INFO(call);
        const std::string got = answer(state, call);
        INFO(got);
        CHECK(got.ends_with(want));
    }
}

} // namespace

TEST_CASE("Basename is what follows a path's last separator", "[lua][path]") {
    check_answers("Basename", {{"'/a/B.c.lua', false", "B.c.lua"},
                               {"'/a/B.c.lua', nil", "B.c.lua"},
                               {"'/a/B.c.lua', true", "B.c"},
                               {"'C:\\\\a\\\\b.lua', true", "b"},
                               {"'/a.b/c', true", "c"},
                               {"'/a/', false", ""},
                               {"'b.lua', false", "b.lua"}});
    check_errors({{"Basename('/a/b.lua')",
                   "base = Basename(fullPath,stripExtension?) -- return the last component of a "
                   "path\n  expected 2 args, but got 1"},
                  {"Basename({}, true)", "attempt to use as string a table value"},
                  {"Basename('/a/b.lua', 1)", "attempt to use as boolean a number value"},
                  {"Basename('', 1)", "attempt to use as boolean a number value"},
                  {"Basename('', false)", "Moho::FILE_Base: Null argument."}});
}

TEST_CASE("Dirname cuts a file's name and keeps a folder whole", "[lua][path]") {
    check_answers("Dirname", {{"'/a/b.lua'", "/a"},
                              {"'/a/b'", "/a/b"},
                              {"'/a/b/'", "/a/b"},
                              {"'/a.b/c'", "/a.b/c"},
                              {"'A\\\\b\\\\c.lua'", "A/b"},
                              {"'b.lua'", ""},
                              {"'/b.lua'", ""},
                              {"'c:/b.lua'", "c:/"},
                              {"'c:/'", "c:/"},
                              {"'c:/a/b.lua'", "c:/a"}});
    check_errors({{"Dirname('/a/b.lua', 1)",
                   "base = Dirname(fullPath) -- return a path with trailing filename removed\n"
                   "  expected 1 args, but got 2"},
                  {"Dirname(nil)", "attempt to use as string a nil value"},
                  {"Dirname('')", "Moho::FILE_DirPrefix: Null argument."}});
}

TEST_CASE("FileCollapsePath collapses . and .. and says whether it could", "[lua][path]") {
    check_answers("FileCollapsePath", {{"'/A/./b//C.lua'", "/A/b/C.lua true"},
                                       {"'/a/b/../c'", "/a/c true"},
                                       {"'/a/b/..'", "/a true"},
                                       {"'/../a'", "/a true"},
                                       {"'/a/../../b/'", "/b true"},
                                       {"'a/../b'", "b true"},
                                       {"'../a'", "../a false"},
                                       {"'a/../../b'", "../b false"},
                                       {"'C:\\\\A\\\\..\\\\b'", "C:/b true"},
                                       {"'c:/../a'", "c:/a true"},
                                       {"'c:../a'", "c:/../a false"},
                                       {"'\\\\\\\\Host\\\\a\\\\..\\\\b'", "//Host/b true"},
                                       {"'/'", "/ true"}});
    check_errors({{"FileCollapsePath()",
                   "path = FileCollapsePath(fullPath) -- collapse out any intermediate /./ or /../ "
                   "directory names from a path\n  expected 1 args, but got 0"},
                  {"FileCollapsePath(true)", "attempt to use as string a boolean value"},
                  {"FileCollapsePath('')", "Moho::FILE_CollapsePath: Null argument."}});
}

TEST_CASE("The game's own calls of the path functions answer as they did", "[lua][path]") {
    check_answers("Dirname", {{"'/mods/BlackOps/mod_info.lua'", "/mods/BlackOps"},
                              {"'/maps/SCMP_009/SCMP_009_scenario.lua'", "/maps/SCMP_009"}});
    check_answers(
        "string.lower",
        {{"(FileCollapsePath('/lua/ui/game/a.lua' .. '/../' .. 'B.lua'))", "/lua/ui/game/b.lua"},
         {"(FileCollapsePath('/lua/ui/a.lua' .. '/../' .. '../sim/b.lua'))", "/lua/sim/b.lua"},
         {"(FileCollapsePath('/lua/ui/a.lua' .. '/../' .. './b.lua'))", "/lua/ui/b.lua"}});
    check_answers("Basename", {{"'/tutorials/tutorial01.lua', true", "tutorial01"},
                               {"'C:\\\\Saves\\\\My game.SCFAsave', true", "My game"}});
}
