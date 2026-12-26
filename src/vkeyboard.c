#include <unistd.h>
#include <linux/input.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#include "lua.h"
#include "lualib.h"

typedef struct vkeyboard {
    int fd;
    bool keys[KEY_MAX];
    bool prev_keys[KEY_MAX];
} vkeyboard;

static int is_event_device(const struct dirent *dir)
{
    return strncmp("event", dir->d_name, 5) == 0;
}

int vlm_get_devices(lua_State *L) {
    lua_newtable(L);

    struct dirent **namelist;
    int ndev = scandir("/dev/input", &namelist, is_event_device, NULL);

    for(int i = 0; i < ndev; i++) {
        char path[256] = {0};
        char name[256] = {0};
        struct input_id id = {0};

        sprintf(path, "/dev/input/%s", namelist[i]->d_name);
        int fd = open(path, O_RDONLY);

        ioctl(fd, EVIOCGNAME(sizeof(name)), name);
        ioctl(fd, EVIOCGID, &id);

        close(fd);
        free(namelist[i]);

        lua_pushinteger(L, i+1);
        lua_newtable(L);

        lua_pushstring(L, "path");
        lua_pushstring(L, path);
        lua_settable(L, -3);

        lua_pushstring(L, "name");
        lua_pushstring(L, name);
        lua_settable(L, -3);

        lua_pushstring(L, "bustype");
        lua_pushinteger(L, id.bustype);
        lua_settable(L, -3);

        lua_pushstring(L, "vendor");
        lua_pushinteger(L, id.vendor);
        lua_settable(L, -3);

        lua_pushstring(L, "product");
        lua_pushinteger(L, id.product);
        lua_settable(L, -3);

        lua_pushstring(L, "version");
        lua_pushinteger(L, id.version);
        lua_settable(L, -3);
        lua_settable(L, -3);
    }
    free(namelist);
    return 1;
}

void destructor(lua_State *L, void *ptr) {
    close(((vkeyboard*)ptr)->fd);
}

int vlm_open_keyboard(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    vkeyboard *keyboard = lua_newuserdatadtor(L, sizeof(vkeyboard), destructor);

    keyboard->fd = open(path, O_RDONLY | O_NONBLOCK);
    if(keyboard->fd < 0) {
        luaL_error(L, "Failed to open device: %s\n", strerror(errno));
    }
    memset(keyboard->prev_keys, 0, KEY_MAX);
    memset(keyboard->keys, 0, KEY_MAX);

    return 1;
}

int vlm_read_keys(lua_State *L) {
    vkeyboard *keyboard = lua_touserdata(L, 1);
    if(!keyboard)
        luaL_error(L, "No keyboard providen\n");
    memcpy(keyboard->prev_keys, keyboard->keys, KEY_MAX);
    struct input_event event[64] = {0};
    int size = read(keyboard->fd, event, sizeof(event));
    if(size < 0)
        return 0;
    size = size / sizeof(struct input_event);
    for(int i = 0; i < size; i++) {
        if(event[i].type == EV_KEY)
            keyboard->keys[event[i].code] = event[i].value > 0;
    }
    return 0;
}

int vlm_is_pressed(lua_State *L) {
    vkeyboard *keyboard = lua_touserdata(L, 1);
    if(!keyboard)
        luaL_error(L, "No keyboard providen\n");
    int key = luaL_checkinteger(L, 2) % KEY_MAX;
    lua_pushboolean(L, !keyboard->keys[key] && keyboard->prev_keys[key]);
    return 1;
}

int vlm_is_hold(lua_State *L) {
    vkeyboard *keyboard = lua_touserdata(L, 1);
    if(!keyboard)
        luaL_error(L, "No keyboard providen\n");
    int key = luaL_checkinteger(L, 2) % KEY_MAX;
    lua_pushboolean(L, keyboard->keys[key]);
    return 1;
}
