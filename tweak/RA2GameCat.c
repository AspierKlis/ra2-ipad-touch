#include <objc/message.h>
#include <objc/runtime.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void *objc_autoreleasePoolPush(void);
extern void objc_autoreleasePoolPop(void *pool);

static const char *kTargetBundleID = "io.github.aspierklis.RA2Touch";
static const char *kLogPath = "/tmp/ra2_gamecat.log";

static void log_line(const char *tag, unsigned long long v, const char *s1, const char *s2) {
    FILE *f = fopen(kLogPath, "a");
    if (!f) return;
    fprintf(f, "%s v=%llu s1=%s s2=%s\n",
            tag ? tag : "(null)",
            v,
            s1 ? s1 : "(null)",
            s2 ? s2 : "(null)");
    fclose(f);
}

static void log_msg(const char *msg) {
    FILE *f = fopen(kLogPath, "a");
    if (!f) return;
    fprintf(f, "%s\n", msg ? msg : "(null)");
    fclose(f);
}

static inline id msg0(id obj, const char *selName) {
    return ((id (*)(id, SEL))objc_msgSend)(obj, sel_registerName(selName));
}

static inline id msg1(id obj, const char *selName, id a1) {
    return ((id (*)(id, SEL, id))objc_msgSend)(obj, sel_registerName(selName), a1);
}

static inline id msg2(id obj, const char *selName, id a1, id a2) {
    return ((id (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName(selName), a1, a2);
}

static inline unsigned long long msg_u64(id obj, const char *selName) {
    return ((unsigned long long (*)(id, SEL))objc_msgSend)(obj, sel_registerName(selName));
}

static inline bool msg_bool1(id obj, const char *selName, id a1) {
    return ((bool (*)(id, SEL, id))objc_msgSend)(obj, sel_registerName(selName), a1);
}

static inline id msg_idx(id obj, const char *selName, unsigned long long idx) {
    return ((id (*)(id, SEL, unsigned long long))objc_msgSend)(obj, sel_registerName(selName), idx);
}

static inline void msg_void(id obj, const char *selName) {
    ((void (*)(id, SEL))objc_msgSend)(obj, sel_registerName(selName));
}

static inline void msg_void1(id obj, const char *selName, id a1) {
    ((void (*)(id, SEL, id))objc_msgSend)(obj, sel_registerName(selName), a1);
}

static inline void msg_void2(id obj, const char *selName, id a1, id a2) {
    ((void (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName(selName), a1, a2);
}

static inline void msg_insert(id obj, id item, unsigned long long idx) {
    ((void (*)(id, SEL, id, unsigned long long))objc_msgSend)(
        obj, sel_registerName("insertObject:atIndex:"), item, idx);
}

static inline const char *nsstr_utf8(id nsstr) {
    if (!nsstr) return NULL;
    return ((const char *(*)(id, SEL))objc_msgSend)(nsstr, sel_registerName("UTF8String"));
}

static inline id make_nsstr(const char *s) {
    Class cls = objc_getClass("NSString");
    if (!cls || !s) return nil;
    return ((id (*)(Class, SEL, const char *))objc_msgSend)(
        cls, sel_registerName("stringWithUTF8String:"), s);
}

static bool is_games_cat(id cat) {
    if (!cat) return false;
    unsigned long long cid = msg_u64(cat, "predictionCategoryID");
    if (cid == 6014ULL) return true;
    id name = msg0(cat, "localizedDisplayName");
    const char *u = nsstr_utf8(name);
    if (u && (strcmp(u, "Games") == 0 || strstr(u, "游戏") != NULL)) return true;
    return false;
}

static id patch_category_map(id map, const char *tag) {
    if (!map) return nil;
    void *pool = objc_autoreleasePoolPush();
    id result = nil;

    id target = make_nsstr(kTargetBundleID);
    id mut = msg0(map, "mutableCopy");
    if (!mut || !target) {
        log_msg("MUTABLE_COPY_FAIL");
        objc_autoreleasePoolPop(pool);
        return map;
    }

    id cats = msg0(mut, "categoryIdentifiers");
    unsigned long long n = cats ? msg_u64(cats, "count") : 0;
    id gamesCat = nil;

    // Collect categories first so removing a category does not mutate while iterating
    id catsCopy = cats ? msg0(cats, "copy") : nil;
    unsigned long long cn = catsCopy ? msg_u64(catsCopy, "count") : 0;

    for (unsigned long long i = 0; i < cn; i++) {
        id cat = msg_idx(catsCopy, "objectAtIndex:", i);
        if (!cat) continue;
        if (is_games_cat(cat)) {
            gamesCat = cat;
            continue;
        }
        unsigned long long cid = msg_u64(cat, "predictionCategoryID");
        // Keep Suggestions (3) and Recently Added (4); remove from Other (1008) or other non-Games categories
        if (cid == 3ULL || cid == 4ULL) continue;

        id apps = msg1(mut, "sortedApplicationIdentifiersForCategoryIdentifier:", cat);
        if (apps && msg_bool1(apps, "containsObject:", target)) {
            id m = msg0(apps, "mutableCopy");
            if (m) {
                msg_void1(m, "removeObject:", target);
                unsigned long long rem = msg_u64(m, "count");
                if (rem == 0) {
                    msg_void1(mut, "removeCategoryIdentifier:", cat);
                } else {
                    msg_void2(mut, "setSortedApplicationIdentifiers:forCategoryIdentifier:", m, cat);
                }
                msg_void(m, "release");
                id cname = msg0(cat, "localizedDisplayName");
                log_line("REMOVED_FROM", cid, tag, nsstr_utf8(cname));
            }
        }
    }

    if (catsCopy) msg_void(catsCopy, "release");

    if (!gamesCat) {
        Class catCls = objc_getClass("SBHLibraryCategoryIdentifier");
        if (catCls) {
            id gName = make_nsstr("Games");
            gamesCat = ((id (*)(Class, SEL, id, unsigned long long, unsigned long long))objc_msgSend)(
                catCls,
                sel_registerName("categoryWithLocalizedDisplayName:categoryID:categoryIndex:"),
                gName, 6014ULL, 8ULL);
            if (gamesCat) {
                msg_void1(mut, "addCategoryIdentifier:", gamesCat);
                log_line("CREATED_GAMES", 6014ULL, tag, "Games");
            }
        }
    }

    if (gamesCat) {
        id gApps = msg1(mut, "sortedApplicationIdentifiersForCategoryIdentifier:", gamesCat);
        bool already = gApps && msg_bool1(gApps, "containsObject:", target);
        if (!already) {
            id gm = nil;
            if (gApps) {
                gm = msg0(gApps, "mutableCopy");
            } else {
                Class arrCls = objc_getClass("NSMutableArray");
                gm = msg0(msg0((id)arrCls, "alloc"), "init");
            }
            if (gm) {
                unsigned long long beforeCnt = msg_u64(gm, "count");
                msg_insert(gm, target, 0);
                msg_void2(mut, "setSortedApplicationIdentifiers:forCategoryIdentifier:", gm, gamesCat);
                unsigned long long afterCnt = msg_u64(gm, "count");
                msg_void(gm, "release");
                log_line("GAMES_UPDATED", afterCnt, tag, kTargetBundleID);
                log_line("GAMES_BEFORE_CNT", beforeCnt, tag, "ok");
            }
        }
    }

    result = msg0(mut, "copy");
    msg_void(mut, "release");

    if (result) {
        id verifyCats = msg1(result, "categoryIdentifiersForApplicationIdentifier:", target);
        unsigned long long vc = verifyCats ? msg_u64(verifyCats, "count") : 0;
        id desc = verifyCats ? msg0(verifyCats, "description") : nil;
        log_line("VERIFY_RESULT_CATS", vc, tag, nsstr_utf8(desc));
    }

    objc_autoreleasePoolPop(pool);
    return result ? msg0(result, "autorelease") : map;
}

typedef bool (*update_fn)(id, SEL, id, unsigned long long, bool, id);
typedef id (*from_url_fn)(id, SEL, id, id *);
typedef void (*notify_fn)(id, SEL, unsigned long long, id);
typedef id (*getter_fn)(id, SEL);

static update_fn orig_update = NULL;
static from_url_fn orig_from_url = NULL;
static notify_fn orig_notify = NULL;
static getter_fn orig_getter = NULL;

static bool hooked_update(id self, SEL _cmd, id map, unsigned long long sid, bool persist, id reason) {
    id patched = patch_category_map(map, "update");
    bool ret = orig_update ? orig_update(self, _cmd, patched, sid, persist, reason) : false;
    log_line("ORIG_UPDATE_RET", ret ? 1ULL : 0ULL, nsstr_utf8(reason), persist ? "persist=1" : "persist=0");
    return ret;
}

static id hooked_from_url(id self, SEL _cmd, id url, id *err) {
    id map = orig_from_url ? orig_from_url(self, _cmd, url, err) : nil;
    id p = url ? msg0(url, "path") : nil;
    log_line("FROM_URL_PATH", 0, nsstr_utf8(p), map ? "map_ok" : "map_nil");
    if (!map) return nil;
    return patch_category_map(map, "fromURL");
}

static void hooked_notify(id self, SEL _cmd, unsigned long long opts, id map) {
    id patched = patch_category_map(map, "notify");
    if (orig_notify) orig_notify(self, _cmd, opts, patched);
}

static id hooked_getter(id self, SEL _cmd) {
    id map = orig_getter ? orig_getter(self, _cmd) : nil;
    if (!map) return nil;
    return patch_category_map(map, "getter");
}

__attribute__((constructor))
static void ra2_gamecat_init(void) {
    log_msg("RA2_GAMECAT_V1_LOADED");
    Class cls = objc_getClass("SBHLibraryCategoryMapProvider");
    if (!cls) {
        log_msg("NO_PROVIDER_CLASS");
        return;
    }

    Method m1 = class_getInstanceMethod(
        cls, sel_registerName("_workQueue_updateLibraryCategoryMap:withSessionId:shouldPersist:reason:"));
    if (m1) {
        orig_update = (update_fn)method_getImplementation(m1);
        method_setImplementation(m1, (IMP)hooked_update);
        log_msg("HOOKED_UPDATE_OK");
    }

    Method m2 = class_getClassMethod(cls, sel_registerName("categoryMapFromURL:error:"));
    if (m2) {
        orig_from_url = (from_url_fn)method_getImplementation(m2);
        method_setImplementation(m2, (IMP)hooked_from_url);
        log_msg("HOOKED_FROM_URL_OK");
    }

    Method m3 = class_getInstanceMethod(
        cls, sel_registerName("_callbackQueue_notifyObserverCategoryMapWasRefreshedWithOptions:refreshedCategoryMap:"));
    if (m3) {
        orig_notify = (notify_fn)method_getImplementation(m3);
        method_setImplementation(m3, (IMP)hooked_notify);
        log_msg("HOOKED_NOTIFY_OK");
    }

    Method m4 = class_getInstanceMethod(cls, sel_registerName("libraryCategoryMap"));
    if (m4) {
        orig_getter = (getter_fn)method_getImplementation(m4);
        method_setImplementation(m4, (IMP)hooked_getter);
        log_msg("HOOKED_GETTER_OK");
    }
}
