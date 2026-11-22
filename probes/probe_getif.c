/* probe_getif.c — 判定 BP_GetInterface 的 ABI 与返回值
 * 用法: ./probe_getif <so路径> <mode>
 *   mode 0: 自然 C 调用（rdi/rsi 不定）
 *   mode 1: rdi=0, rsi=0
 *   mode 2: rdi=&"BP_INTERFACE", rsi=12
 *   mode 3: rdi=&"zzzzzz", rsi=6
 *   mode 4: rdi=0, rsi=0 但先调 BP_Initialize（返回 0 才继续）
 * 编译: gcc -O0 -o probe_getif probe_getif.c -ldl
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <link.h>
#include <signal.h>
#include <unistd.h>

static void *g_base = NULL;

static void segv(int sig) {
    char m[128];
    int n = snprintf(m, sizeof m, "\nPROBE_SIGNAL sig=%d (%s)\n", sig,
                     sig == SIGSEGV ? "SIGSEGV" : sig == SIGBUS ? "SIGBUS" : "other");
    write(2, m, n);
    _exit(139);
}

/* 读一个指针，若落在已映射区则安全 */
static int readable(const void *p) {
    /* 用 mincore 太绕，直接靠信号保护 + 尝试读 */
    return p != NULL;
}

static void describe_ptr(const char *tag, uint64_t v, void *anchor) {
    Dl_info di;
    if (v == 0) { printf("%s = 0x0\n", tag); return; }
    memset(&di, 0, sizeof di);
    if (dladdr((void *)v, &di) && di.dli_fbase) {
        uint64_t off = v - (uint64_t)di.dli_fbase;
        printf("%s = %#lx  in=[%s] off_in_so=%#lx  nearest_sym=%s\n",
               tag, (unsigned long)v, di.dli_fname ? di.dli_fname : "?",
               (unsigned long)off, di.dli_sname ? di.dli_sname : "(none)");
    } else {
        printf("%s = %#lx  (不在任何已加载模块内 → 应为堆/匿名映射)\n", tag, (unsigned long)v);
    }
    (void)anchor;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <so> <mode 0..4>\n", argv[0]); return 2; }
    signal(SIGSEGV, segv);
    signal(SIGBUS, segv);

    int mode = atoi(argv[2]);
    void *h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { printf("DLOPEN_FAIL: %s\n", dlerror()); return 3; }
    printf("DLOPEN_OK\n");

    void *gi = dlsym(h, "BP_GetInterface");
    void *ini = dlsym(h, "BP_Initialize");
    void *shu = dlsym(h, "BP_Shutdown");
    printf("dlsym BP_GetInterface = %p\n", gi);
    printf("dlsym BP_Initialize    = %p\n", ini);
    printf("dlsym BP_Shutdown      = %p\n", shu);
    if (!gi) { printf("NO_SYM\n"); return 4; }

    Dl_info di;
    memset(&di, 0, sizeof di);
    dladdr(gi, &di);
    g_base = di.dli_fbase;
    printf("module_base = %p\n", g_base);
    printf("offset_of_BP_GetInterface_in_so = %#lx\n",
           (unsigned long)((uint64_t)gi - (uint64_t)g_base));

    if (mode == 4) {
        if (!ini) { printf("NO_INIT_SYM\n"); return 5; }
        typedef uint64_t (*ini_t)(void);
        printf("calling BP_Initialize ...\n"); fflush(stdout);
        uint64_t r = ((ini_t)ini)();
        printf("BP_Initialize returned %ld (0x%lx)\n", (long)r, (unsigned long)r);
        fflush(stdout);
    }

    /* ---- 调 BP_GetInterface ---- */
    uint64_t rax = 0;
    static char namebuf[] = "BP_INTERFACE";
    static char zzz[] = "zzzzzz";
    typedef uint64_t (*gi_t)(void);

    printf("\n-- calling BP_GetInterface, mode=%d --\n", mode);
    fflush(stdout);

    if (mode == 0) {
        rax = ((gi_t)gi)();
    } else if (mode == 1) {
        register uint64_t rdi __asm__("rdi") = 0;
        register uint64_t rsi __asm__("rsi") = 0;
        __asm__ volatile(
            "call *%[f]"
            : "=a"(rax)
            : [f] "r"(gi), "r"(rdi), "r"(rsi)
            : "rcx", "rdx", "r8", "r9", "r10", "r11", "memory");
    } else if (mode == 2) {
        register uint64_t rdi __asm__("rdi") = (uint64_t)namebuf;
        register uint64_t rsi __asm__("rsi") = 12;
        __asm__ volatile(
            "call *%[f]"
            : "=a"(rax)
            : [f] "r"(gi), "r"(rdi), "r"(rsi)
            : "rcx", "rdx", "r8", "r9", "r10", "r11", "memory");
    } else if (mode == 3) {
        register uint64_t rdi __asm__("rdi") = (uint64_t)zzz;
        register uint64_t rsi __asm__("rsi") = 6;
        __asm__ volatile(
            "call *%[f]"
            : "=a"(rax)
            : [f] "r"(gi), "r"(rdi), "r"(rsi)
            : "rcx", "rdx", "r8", "r9", "r10", "r11", "memory");
    } else {
        rax = ((gi_t)gi)();
    }

    printf("RETVAL = %#lx (%ld)\n", (unsigned long)rax, (long)rax);
    fflush(stdout);

    if (rax && readable((void *)rax)) {
        printf("\n-- 前 16 个 qword @ RETVAL --\n");
        uint64_t *p = (uint64_t *)rax;
        for (int i = 0; i < 16; i++) {
            uint64_t v = 0;
            /* 逐字段读取，若不可读会触发 SIGSEGV 由 handler 报出 */
            v = p[i];
            char tag[32]; snprintf(tag, sizeof tag, "  [%2d]", i);
            describe_ptr(tag, v, gi);
            fflush(stdout);
        }
    } else if (rax) {
        printf("RETVAL 非 0 但不可读，跳过解引用\n");
    }

    printf("\nPROBE_DONE mode=%d\n", mode);
    fflush(stdout);
    return 0;
}
