// Adapted from soluna-snake (see canvas/LICENSE).
#include <emscripten.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

// The linked extension receives the canvas table as its single Lua argument.
extern int soluna_canvas_init(lua_State *s);

static lua_State *L;

EM_JS(void, draw_sprite, (const char *id, double x, double y, double k, double ox, double oy), {
    Module.canvasGame.sprite(UTF8ToString(id), x, y, k, ox, oy);
})
static int sprite(lua_State *s) {
    draw_sprite(luaL_checkstring(s,1),lua_tonumber(s,2),lua_tonumber(s,3),
                luaL_optnumber(s,4,1),luaL_optnumber(s,5,-.5),luaL_optnumber(s,6,-.5));
    return 0;
}

EM_JS(void, draw_layer, (int push, double k, double angle, double x, double y), {
    Module.canvasGame.layer(push,k,angle,x,y);
})
static int layer(lua_State *s) {
    int n=lua_gettop(s);
    if (!n) { draw_layer(0,0,0,0,0); return 0; }
    draw_layer(n,lua_tonumber(s,1),n==4 ? lua_tonumber(s,2) : 0,
               lua_tonumber(s,n-1),lua_tonumber(s,n));
    return 0;
}

EM_JS(void, draw_label, (const char *text, double x, double y, int w, int h, int size, int color, const char *align), {
    Module.canvasGame.label(UTF8ToString(text),x,y,w,h,size,color,UTF8ToString(align));
})
static int label(lua_State *s) {
    draw_label(luaL_checkstring(s,1),lua_tonumber(s,2),lua_tonumber(s,3),
        lua_tointeger(s,4),lua_tointeger(s,5),lua_tointeger(s,6),
        (int)lua_tointeger(s,7),luaL_checkstring(s,8));
    return 0;
}

static int action(lua_State *s) {
    EM_ASM({Module.canvasGame.action(UTF8ToString($0),UTF8ToString($1));},
        luaL_checkstring(s,1),luaL_checkstring(s,2));
    return 0;
}

static int check(int status) {
    if (status==LUA_OK) return 1;
    EM_ASM({console.error(UTF8ToString($0));},lua_tostring(L,-1));
    lua_pop(L,1);
    return 0;
}

EMSCRIPTEN_KEEPALIVE int boot(int width,int height) {
    L=luaL_newstate();
    if (!L) return 0;
    luaL_openlibs(L);
    static const luaL_Reg methods[]={
        {"sprite",sprite},{"layer",layer},{"label",label},
        {"action",action},{NULL,NULL}
    };
    luaL_newlib(L,methods);
    lua_pushcfunction(L,soluna_canvas_init);
    lua_pushvalue(L,-2);
    if (!check(lua_pcall(L,1,0,0))) return 0;
    lua_setglobal(L,"canvas");
    if (!check(luaL_loadfile(L,"canvas.lua"))) return 0;
    lua_pushinteger(L,width);
    lua_pushinteger(L,height);
    return check(lua_pcall(L,2,0,0));
}

EMSCRIPTEN_KEEPALIVE int event(const char *type,double x,double y,const char *str) {
    lua_getglobal(L,"callbacks");
    lua_getfield(L,-1,type);
    lua_remove(L,-2);
    if (lua_isnil(L,-1)) { lua_pop(L,1); return 1; }
    lua_pushnumber(L,x);
    lua_pushnumber(L,y);
    lua_pushstring(L,str);
    return check(lua_pcall(L,3,0,0));
}
