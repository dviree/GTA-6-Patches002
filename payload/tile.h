/* tile.h -- a tile in the PS5 Media tab that opens the web UI (same method as ViceTuner's tile):
 * /user/app/GTXP00001/sce_sys/param.json (web app, applicationCategoryType 65536, deeplinkUri
 * http://127.0.0.1:8095/) + icon0.png, registered with libSceAppInstUtil. Skipped when the files
 * on disk are already the same. Included by main.c after web.h. */
#define XP_TILE_ID "GTXP00001"

#ifndef HOST_TEST
int sceAppInstUtilInitialize(void);
int sceAppInstUtilAppInstallAll(void *);
#endif

static int tile_same(const char *path, const void *b, size_t n) {
    static char cur[600];
    FILE *f = fopen(path, "rb");
    size_t r;
    if (!f) return 0;
    if (n <= sizeof(cur)) {
        r = fread(cur, 1, sizeof(cur), f);
        fclose(f);
        return r == n && !memcmp(cur, b, n);
    }
    fseek(f, 0, SEEK_END);
    r = (size_t)ftell(f);
    fclose(f);
    return r == n;
}

static int tile_write(const char *path, const void *b, size_t n) {
    FILE *f = fopen(path, "wb");
    size_t w;
    if (!f) return -1;
    w = fwrite(b, 1, n, f);
    fclose(f);
    return w == n ? 0 : -1;
}

static int tile_setup(void) {
    char param[600];
    const char *dir = "/user/app/" XP_TILE_ID, *sys = "/user/app/" XP_TILE_ID "/sce_sys";
    const char *pp = "/user/app/" XP_TILE_ID "/sce_sys/param.json", *ip = "/user/app/" XP_TILE_ID "/sce_sys/icon0.png";
    int n = snprintf(param, sizeof(param),
                     "{\n  \"applicationCategoryType\": 65536,\n  \"titleId\": \"%s\",\n"
                     "  \"deeplinkUri\": \"http://127.0.0.1:%u/\",\n  \"localizedParameters\": {\n"
                     "    \"defaultLanguage\": \"en-US\",\n    \"en-US\": {\n      \"titleName\": \"GTAVI XML Patch\"\n    }\n  }\n}\n",
                     XP_TILE_ID, (unsigned)XP_WEB_PORT);
    if (n <= 0 || (size_t)n >= sizeof(param)) return -1;
    if (tile_same(pp, param, (size_t)n) && tile_same(ip, XP_WEB_ICON512, sizeof(XP_WEB_ICON512))) {
        logmsg("INFO", "tile: Media tab tile already in place");
        return 0;
    }
#ifdef HOST_TEST
    (void)dir; (void)sys; (void)tile_write;
    return 1;
#else
    int rc = sceAppInstUtilInitialize();
    if (rc) { logmsg("WARN", "tile: sceAppInstUtilInitialize 0x%08x: no Media tab tile", rc); return -1; }
    mkdir("/user/app", 0700);
    mkdir(dir, 0755);
    mkdir(sys, 0755);
    if (tile_write(pp, param, (size_t)n) || tile_write(ip, XP_WEB_ICON512, sizeof(XP_WEB_ICON512))) {
        logmsg("WARN", "tile: cannot write %s", sys);
        return -1;
    }
    typedef int (*install_fn)(const char *, const char *, void *);
    install_fn fn = NULL;
    uint32_t h = 0;
    if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &h))
        fn = (install_fn)kernel_dynlib_resolve(-1, h, "Wudg3Xe3heE"); /* sceAppInstUtilAppInstallTitleDir */
    rc = fn ? fn(XP_TILE_ID, "/user/app/", NULL) : sceAppInstUtilAppInstallAll(NULL);
    logmsg(rc ? "WARN" : "OK", "tile: GTAVI XML Patch tile in the Media tab (rc 0x%08x)", rc);
    return rc ? -1 : 0;
#endif
}
