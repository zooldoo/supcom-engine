// Moho's argument-count error, raised from one helper (lua/arg_count.hpp):
// the function's help text, then "expected <n> args, but got <got>"
// (kLuaExpectedArgsWarning), or its range form, as ClearFrame and MATH_Lerp
// raise it (faf-re Sim.cpp, SCR_Math.cpp).

#include <catch2/catch_test_macros.hpp>

#include "blueprints/blueprint_store.hpp"
#include "lua/arg_count.hpp"
#include "lua/lua_state.hpp"
#include "lua/moho_bindings.hpp"
#include "lua/sim_bindings.hpp"
#include "sim/sim_state.hpp"

#include <string>

namespace {

/// The error `code` raises in `state` (after Lua's position, if it adds
/// one), or "" when it ran.
std::string error_of(osc::lua::LuaState& state, const char* code) {
    auto r = state.do_string(code);
    return r.ok() ? std::string() : r.error().message;
}

int takes_two(lua_State* L) {
    if (lua_gettop(L) != 2) return osc::lua::arg_count_error(L, "TakesTwo(a, b)", 2, lua_gettop(L));
    lua_pushstring(L, "answered");
    return 1;
}

int takes_one_to_three(lua_State* L) {
    const int n = lua_gettop(L);
    if (n < 1 || n > 3) return osc::lua::arg_range_error(L, "TakesOneToThree(a[, b, c])", 1, 3, n);
    lua_pushstring(L, "answered");
    return 1;
}

} // namespace

TEST_CASE("The argument-count error reads as Moho's", "[lua][args]") {
    osc::lua::LuaState state;
    state.register_function("TakesTwo", takes_two);
    state.register_function("TakesOneToThree", takes_one_to_three);

    CHECK(error_of(state, "assert(TakesTwo(1, 2) == 'answered')").empty());
    CHECK(error_of(state, "TakesTwo(1)").ends_with("TakesTwo(a, b)\n  expected 2 args, but got 1"));
    CHECK(error_of(state, "TakesTwo(1, 2, 3)")
              .ends_with("TakesTwo(a, b)\n  expected 2 args, but got 3"));

    CHECK(error_of(state, "assert(TakesOneToThree(1, 2) == 'answered')").empty());
    CHECK(error_of(state, "TakesOneToThree()")
              .ends_with("TakesOneToThree(a[, b, c])\n  expected between 1 and 3 args, but got 0"));
    CHECK(error_of(state, "TakesOneToThree(1, 2, 3, 4)")
              .ends_with("TakesOneToThree(a[, b, c])\n  expected between 1 and 3 args, but got 4"));

    // It raises: a pcall gets it, and the binding answers nothing.
    CHECK(error_of(state, R"(
        local ok, err = pcall(TakesTwo)
        assert(not ok, 'answered')
        assert(string.find(err, 'expected 2 args, but got 0', 1, true), err)
    )")
              .empty());
}

TEST_CASE("A binding that counts its arguments raises Moho's words", "[lua][args]") {
    osc::lua::LuaState state;
    osc::lua::register_core_bindings(state);
    // MATH_Lerp's own usage, as Moho registers it (the engine's message had
    // been "MATH_Lerp: expected between 3 and 5 args").
    CHECK(error_of(state, "MATH_Lerp(1, 2)")
              .ends_with("MATH_Lerp(s, a, b) or MATH_Lerp(s, sMin, sMax, a, b) -> number -- linear "
                         "interpolation from a (at s=0 or s=sMin) to b (at s=1 or s=sMax)\n"
                         "  expected between 3 and 5 args, but got 2"));
}

TEST_CASE("DamageArea and DamageRing raise Moho's errors for the arguments it refuses",
          "[lua][args][damage]") {
    osc::lua::LuaState state;
    osc::blueprints::BlueprintStore store{state.raw()};
    osc::sim::SimState sim{state.raw(), &store};
    osc::lua::register_moho_bindings(state, sim);
    osc::lua::register_sim_bindings(state, sim);
    struct Refused {
        const char* call;
        const char* error;
    };
    const auto area_help = std::string(
        "DamageArea(instigator,location,radius,amount,damageType,damageFriendly,[damageSelf])");
    const auto ring_help = std::string("DamageRing(instigator,location,minRadius,maxRadius,amount,"
                                       "damageType,damageFriendly,[damageSelf])");

    CHECK(error_of(state, "DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal')")
              .ends_with(area_help + "\n  expected between 6 and 7 args, but got 5"));
    CHECK(error_of(state, "DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal', true, true, 1)")
              .ends_with(area_help + "\n  expected between 6 and 7 args, but got 8"));
    CHECK(error_of(state, "DamageRing(nil, {1, 0, 1}, 1, 2, 3, 'Normal')")
              .ends_with(ring_help + "\n  expected between 7 and 8 args, but got 6"));
    CHECK(error_of(state, "DamageRing(nil, {1, 0, 1}, 1, 2, 3, 'Normal', true, true, 1)")
              .ends_with(ring_help + "\n  expected between 7 and 8 args, but got 9"));

    for (const Refused& r : {
             Refused{"DamageArea(nil, {1, 0, 1}, nil, 3, 'Normal', true)",
                     "attempt to use as number a nil value"},
             Refused{"DamageArea(nil, {1, 0, 1}, 2, '3', 'Normal', true)",
                     "attempt to use as number a string value"},
             Refused{"DamageArea(nil, {1, 0, 1}, 2, 3, nil, true)",
                     "attempt to use as string a nil value"},
             Refused{"DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal', 1)",
                     "attempt to use as boolean a number value"},
             Refused{"DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal', true, 1)",
                     "attempt to use as boolean a number value"},
             Refused{"DamageArea({}, {1, 0, 1}, 2, 3, 'Normal', true)",
                     "Expected a game object. (Did you call with '.' instead of ':'?)"},
             Refused{"DamageArea(nil, nil, 2, 3, 'Normal', true)", "attempt to index a nil value"},
             Refused{"DamageArea(nil, {1, 0}, 2, 3, 'Normal', true)",
                     "attempt to get as number a nil value"},
             Refused{"DamageArea(nil, {1, 0, 1}, 0, 0, 'Normal', true)", "0 damage specified."},
             Refused{"DamageArea(nil, {1, 0, 1}, 0, 3, 'Normal', true)", "0 radius specified."},
             Refused{"DamageRing(nil, {1, 0, 1}, nil, 2, 3, 'Normal', true)",
                     "attempt to use as number a nil value"},
             Refused{"DamageRing(nil, {1, 0, 1}, 1, nil, 3, 'Normal', true)",
                     "attempt to use as number a nil value"},
             Refused{"DamageRing(nil, {1, 0, 1}, 1, 2, nil, 'Normal', true)",
                     "attempt to use as number a nil value"},
             Refused{"DamageRing(nil, {1, 0, 1}, 1, 2, 3, nil, true)",
                     "attempt to use as string a nil value"},
             Refused{"DamageRing(nil, {1, 0, 1}, 0, 0, 0, 'Normal', true)", "0 damage specified."},
             Refused{"DamageRing(nil, {1, 0, 1}, 0, 0, 3, 'Normal', true)",
                     "0 min radius specified."},
             Refused{"DamageRing(nil, {1, 0, 1}, 1, 0, 3, 'Normal', true)",
                     "0 max radius specified."},
             Refused{"DamageRing(nil, {1, 0, 1}, 2, 2, 3, 'Normal', true)",
                     "Max radius must be greater than min radius."},
         }) {
        CAPTURE(r.call, error_of(state, r.call));
        CHECK(error_of(state, r.call).ends_with(r.error));
    }
}

TEST_CASE("DamageArea and DamageRing take what Moho takes, a negative amount or radius with it",
          "[lua][args][damage]") {
    osc::lua::LuaState state;
    osc::blueprints::BlueprintStore store{state.raw()};
    osc::sim::SimState sim{state.raw(), &store};
    osc::lua::register_moho_bindings(state, sim);
    osc::lua::register_sim_bindings(state, sim);
    for (const char* call : {
             "DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal', nil)",
             "DamageArea(nil, {1, 0, 1}, 2, 3, 'Normal', true, false)",
             "DamageArea(nil, {1, 0, 1}, 2, -3, 'Normal', true)",
             "DamageArea(nil, {1, 0, 1}, -2, 3, 'Normal', true)",
             "DamageRing(nil, {1, 0, 1}, 1, 2, 3, 'Normal', true)",
             "DamageRing(nil, {1, 0, 1}, 1, 2, -3, 'Normal', true)",
             "DamageRing(nil, {1, 0, 1}, -2, -1, 3, 'Normal', true)",
         }) {
        CAPTURE(call);
        CHECK(error_of(state, call).empty());
    }
}
