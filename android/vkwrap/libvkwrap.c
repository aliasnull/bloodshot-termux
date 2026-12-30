// libvkwrap: LD_PRELOAD Vulkan proxy for Termux / Android.
//
// Redirects wgpu-native's dlopen("libvulkan.so") to this library, forwards every
// Vulkan call to the Android system loader, and runs SPIRV-Tools `spirv-opt -O`
// on large SPIR-V modules passed to vkCreateShaderModule. The optimization
// removes function-local OpVariables / non-inlined helper functions; Adreno's
// libllvm-qgl shader compiler SIGSEGVs on the raw naga output for the Bloodshot
// path tracer, and accepts the optimized module.
//
// Environment:
//   BLOODSHOT_SPV_OPT=0        disable optimization
//   BLOODSHOT_SPV_CACHE=DIR    cache directory (default $XDG_CACHE_HOME or
//                              $HOME/.cache)/bloodshot/spv-opt
//   BLOODSHOT_SPV_MIN_BYTES=N  only optimize modules >= N bytes (default 4096)
//   BLOODSHOT_VKWRAP_DEBUG=1   log decisions to stderr
#define _GNU_SOURCE
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vulkan/vulkan_core.h>

extern char **environ;
extern void *__loader_dlopen(const char *filename, int flags, const void *caller_addr);

typedef PFN_vkGetInstanceProcAddr (*GetIPA)(VkInstance, const char *);
typedef PFN_vkGetDeviceProcAddr (*GetDPA)(VkDevice, const char *);

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static void *g_real_handle;
static PFN_vkGetInstanceProcAddr g_real_gipa;
static PFN_vkGetDeviceProcAddr g_real_gdpa;
static PFN_vkCreateShaderModule g_real_shader_module;
static char g_self_path[PATH_MAX];

static int debug_on(void) {
    const char *v = getenv("BLOODSHOT_VKWRAP_DEBUG");
    return v && v[0] && strcmp(v, "0") != 0;
}
static void dbg(const char *fmt, ...) {
    if (!debug_on()) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fflush(stderr);
}

/* ---------------- SHA-256 ---------------- */
typedef struct { uint32_t s[8]; uint64_t len; uint8_t buf[64]; size_t n; } Sha256;
static uint32_t ror32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static const uint32_t K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
static void sha_block(Sha256 *c, const uint8_t *p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[i*4]<<24)|((uint32_t)p[i*4+1]<<16)|((uint32_t)p[i*4+2]<<8)|p[i*4+3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ror32(w[i-15],7) ^ ror32(w[i-15],18) ^ (w[i-15]>>3);
        uint32_t s1 = ror32(w[i-2],17) ^ ror32(w[i-2],19) ^ (w[i-2]>>10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=c->s[0],b=c->s[1],cc=c->s[2],d=c->s[3],e=c->s[4],f=c->s[5],g=c->s[6],h=c->s[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = ror32(e,6) ^ ror32(e,11) ^ ror32(e,25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + S1 + ch + K[i] + w[i];
        uint32_t S0 = ror32(a,2) ^ ror32(a,13) ^ ror32(a,22);
        uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->s[0]+=a; c->s[1]+=b; c->s[2]+=cc; c->s[3]+=d; c->s[4]+=e; c->s[5]+=f; c->s[6]+=g; c->s[7]+=h;
}
static void sha_init(Sha256 *c) {
    c->s[0]=0x6a09e667; c->s[1]=0xbb67ae85; c->s[2]=0x3c6ef372; c->s[3]=0xa54ff53a;
    c->s[4]=0x510e527f; c->s[5]=0x9b05688c; c->s[6]=0x1f83d9ab; c->s[7]=0x5be0cd19;
    c->len = 0; c->n = 0;
}
static void sha_update(Sha256 *c, const void *data, size_t len) {
    const uint8_t *p = data;
    c->len += len;
    if (c->n) {
        size_t take = 64 - c->n < len ? 64 - c->n : len;
        memcpy(c->buf + c->n, p, take);
        c->n += take; p += take; len -= take;
        if (c->n == 64) { sha_block(c, c->buf); c->n = 0; }
    }
    while (len >= 64) { sha_block(c, p); p += 64; len -= 64; }
    if (len) { memcpy(c->buf, p, len); c->n = len; }
}
static void sha_final_hex(Sha256 *c, char out[65]) {
    uint64_t bits = c->len * 8;
    uint8_t pad = 0x80;
    sha_update(c, &pad, 1);
    uint8_t z = 0;
    while (c->n != 56) sha_update(c, &z, 1);
    uint8_t lenb[8];
    for (int i = 0; i < 8; i++) lenb[i] = (uint8_t)(bits >> (56 - i*8));
    sha_update(c, lenb, 8);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 4; j++) {
            uint8_t b = (uint8_t)(c->s[i] >> (24 - j*8));
            out[i*8 + j*2] = hex[b >> 4];
            out[i*8 + j*2 + 1] = hex[b & 15];
        }
    out[64] = 0;
}

/* ---------------- filesystem helpers ---------------- */
static int mkdir_p(const char *path) {
    char tmp[PATH_MAX];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof tmp) return -1;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
    return 0;
}
static uint8_t *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0 || (n & 3) != 0) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t *buf = malloc((size_t)n);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    fclose(f);
    *size = (size_t)n;
    return buf;
}
static int write_file(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = fwrite(data, 1, size, f) == size;
    if (fclose(f) != 0) ok = 0;
    return ok ? 0 : -1;
}
static void cache_dir(char *out, size_t cap) {
    const char *d = getenv("BLOODSHOT_SPV_CACHE");
    if (d && d[0]) { snprintf(out, cap, "%s", d); return; }
    const char *xdg = getenv("XDG_CACHE_HOME");
    if (xdg && xdg[0]) { snprintf(out, cap, "%s/bloodshot/spv-opt", xdg); return; }
    const char *home = getenv("HOME");
    if (home && home[0]) { snprintf(out, cap, "%s/.cache/bloodshot/spv-opt", home); return; }
    snprintf(out, cap, "/data/local/tmp/bloodshot-spv-opt");
}

/* Run spirv-opt on IN -> OUT. Default: `-O --skip-validation`.
   BLOODSHOT_SPV_OPT_LEVEL=O|Os selects the standard preset;
   BLOODSHOT_SPV_PASSES overrides with a comma-separated pass list
   (e.g. "--eliminate-dead-branches,--ssa-rewrite"). */
static int run_spirv_opt(const char *in, const char *out) {
    const char *tool = getenv("BLOODSHOT_SPIRV_OPT");
    if (!tool || !tool[0]) tool = "spirv-opt";
    char *argv[64];
    int argc = 0;
    argv[argc++] = (char *)tool;
    const char *cfg = getenv("BLOODSHOT_SPV_CONFIG");
    const char *passes = getenv("BLOODSHOT_SPV_PASSES");
    if (cfg && cfg[0]) {
        static char cfgarg[PATH_MAX + 16];
        snprintf(cfgarg, sizeof cfgarg, "-Oconfig=%s", cfg);
        argv[argc++] = cfgarg;
        argv[argc++] = (char *)"--skip-validation";
    } else if (passes && passes[0]) {
        static char passbuf[4096];
        snprintf(passbuf, sizeof passbuf, "%s", passes);
        for (char *tok = strtok(passbuf, ","); tok && argc < 58; tok = strtok(NULL, ",")) {
            while (*tok == ' ') tok++;
            if (*tok) argv[argc++] = tok;
        }
    } else {
        const char *lvl = getenv("BLOODSHOT_SPV_OPT_LEVEL");
        if (lvl && strcmp(lvl, "Os") == 0) argv[argc++] = (char *)"-Os";
        else argv[argc++] = (char *)"-O";
        argv[argc++] = (char *)"--skip-validation";
    }
    argv[argc++] = (char *)in;
    argv[argc++] = (char *)"-o";
    argv[argc++] = (char *)out;
    argv[argc] = NULL;
    pid_t pid;
    int rc = posix_spawnp(&pid, tool, NULL, NULL, argv, environ);
    if (rc != 0) return -1;
    int st = 0;
    while (waitpid(pid, &st, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

/* Returns malloc'd optimized SPIR-V (or NULL to use the input unchanged). */
static uint8_t *optimize_spirv(const uint32_t *code, size_t code_size, size_t *out_size) {
    const char *off = getenv("BLOODSHOT_SPV_OPT");
    if (off && strcmp(off, "0") == 0) return NULL;
    const char *min_s = getenv("BLOODSHOT_SPV_MIN_BYTES");
    size_t min_bytes = min_s && min_s[0] ? (size_t)strtoull(min_s, NULL, 10) : 4096;
    if (code_size < min_bytes) return NULL;
    if ((code_size & 3) != 0) return NULL;

    char dir[PATH_MAX], final[PATH_MAX + 96], in[PATH_MAX + 120], out[PATH_MAX + 120];
    cache_dir(dir, sizeof dir);
    if (mkdir_p(dir) != 0) return NULL;
    /* Separate caches per optimizer configuration. */
    const char *cfg_key = getenv("BLOODSHOT_SPV_CONFIG");
    const char *passes_key = getenv("BLOODSHOT_SPV_PASSES");
    const char *lvl_key = getenv("BLOODSHOT_SPV_OPT_LEVEL");
    char variant[128];
    if (cfg_key && cfg_key[0]) {
        Sha256 vsha;
        sha_init(&vsha);
        size_t cn = 0;
        uint8_t *cb = read_file(cfg_key, &cn);
        if (cb) { sha_update(&vsha, cb, cn); free(cb); }
        else sha_update(&vsha, cfg_key, strlen(cfg_key));
        char vhex[65];
        sha_final_hex(&vsha, vhex);
        snprintf(variant, sizeof variant, "cfg-%s", vhex);
    } else if (passes_key && passes_key[0]) {
        Sha256 vsha;
        sha_init(&vsha);
        sha_update(&vsha, passes_key, strlen(passes_key));
        char vhex[65];
        sha_final_hex(&vsha, vhex);
        snprintf(variant, sizeof variant, "custom-%s", vhex);
    } else if (lvl_key && lvl_key[0]) {
        snprintf(variant, sizeof variant, "%s", lvl_key);
    } else {
        snprintf(variant, sizeof variant, "O");
    }

    Sha256 sha;
    sha_init(&sha);
    sha_update(&sha, code, code_size);
    char hex[65];
    sha_final_hex(&sha, hex);
    snprintf(final, sizeof final, "%s/%s/%s.spv", dir, variant, hex);

    char vdir[PATH_MAX + 160];
    snprintf(vdir, sizeof vdir, "%s/%s", dir, variant);
    mkdir_p(vdir);
    pthread_mutex_lock(&g_lock);
    uint8_t *cached = read_file(final, out_size);
    if (cached) {
        pthread_mutex_unlock(&g_lock);
        dbg("vkwrap: spv cache hit %s (%zu B)\n", hex, *out_size);
        return cached;
    }
    snprintf(in, sizeof in, "%s/%s.%d.in.spv", dir, hex, (int)getpid());
    snprintf(out, sizeof out, "%s/%s.%d.out.spv", dir, hex, (int)getpid());
    uint8_t *result = NULL;
    if (write_file(in, code, code_size) == 0) {
        if (run_spirv_opt(in, out) == 0) {
            size_t osz = 0;
            uint8_t *opt = read_file(out, &osz);
            if (opt) {
                if (rename(out, final) == 0) {
                    result = opt;
                    *out_size = osz;
                    dbg("vkwrap: spv optimized %s %zu -> %zu B\n", hex, code_size, osz);
                } else {
                    free(opt);
                }
            }
        } else {
            dbg("vkwrap: spirv-opt failed for %s\n", hex);
        }
    }
    unlink(in);
    unlink(out);
    pthread_mutex_unlock(&g_lock);
    return result;
}

/* ---------------- Vulkan proxy ---------------- */
static void ensure_self_path(void) {
    if (g_self_path[0]) return;
    const char *env = getenv("BLOODSHOT_VKWRAP_SELF");
    if (env && env[0]) { snprintf(g_self_path, sizeof g_self_path, "%s", env); return; }
    Dl_info info;
    if (dladdr((void *)&dlopen, &info) && info.dli_fname)
        snprintf(g_self_path, sizeof g_self_path, "%s", info.dli_fname);
}

static void ensure_real(void) {
    if (g_real_gipa) return;
    pthread_mutex_lock(&g_lock);
    if (!g_real_gipa) {
        void *(*loader)(const char *, int, const void *) = __loader_dlopen;
        const char *real_path = getenv("BLOODSHOT_VKWRAP_REAL");
        if (!real_path || !real_path[0]) real_path = "/system/lib64/libvulkan.so";
        void *h = loader(real_path, RTLD_NOW | RTLD_LOCAL, (void *)&ensure_real);
        if (!h) dbg("vkwrap: dlopen %s failed: %s\n", real_path, dlerror() ? dlerror() : "?");
        if (!h) h = loader("/vendor/lib64/libvulkan.so", RTLD_NOW | RTLD_LOCAL, (void *)&ensure_real);
        if (h) {
            g_real_gipa = (PFN_vkGetInstanceProcAddr)dlsym(h, "vkGetInstanceProcAddr");
            g_real_gdpa = (PFN_vkGetDeviceProcAddr)dlsym(h, "vkGetDeviceProcAddr");
            g_real_handle = h;
        }
        dbg("vkwrap: real handle=%p gipa=%p gdpa=%p\n", h, (void *)g_real_gipa, (void *)g_real_gdpa);
    }
    pthread_mutex_unlock(&g_lock);
}

static VKAPI_ATTR VkResult VKAPI_CALL wrap_create_shader_module(
    VkDevice device, const VkShaderModuleCreateInfo *create_info,
    const VkAllocationCallbacks *allocator, VkShaderModule *shader_module) {
    ensure_real();
    if (!g_real_shader_module && g_real_gdpa)
        g_real_shader_module = (PFN_vkCreateShaderModule)g_real_gdpa(device, "vkCreateShaderModule");
    if (!g_real_shader_module) return VK_ERROR_INITIALIZATION_FAILED;
    if (!create_info || !create_info->pCode || create_info->codeSize == 0)
        return g_real_shader_module(device, create_info, allocator, shader_module);

    size_t osz = 0;
    uint8_t *opt = optimize_spirv(create_info->pCode, create_info->codeSize, &osz);
    if (!opt)
        return g_real_shader_module(device, create_info, allocator, shader_module);
    VkShaderModuleCreateInfo copy = *create_info;
    copy.pCode = (const uint32_t *)opt;
    copy.codeSize = osz;
    VkResult r = g_real_shader_module(device, &copy, allocator, shader_module);
    free(opt);
    return r;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL wrap_get_device_proc_addr(VkDevice device, const char *name) {
    ensure_real();
    if (!g_real_gdpa) return NULL;
    if (name && strcmp(name, "vkCreateShaderModule") == 0)
        return (PFN_vkVoidFunction)wrap_create_shader_module;
    if (name && strcmp(name, "vkGetDeviceProcAddr") == 0)
        return (PFN_vkVoidFunction)wrap_get_device_proc_addr;
    return g_real_gdpa(device, name);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char *name) {
    ensure_real();
    if (!name) return NULL;
    if (strcmp(name, "vkCreateShaderModule") == 0)
        return (PFN_vkVoidFunction)wrap_create_shader_module;
    if (strcmp(name, "vkGetDeviceProcAddr") == 0)
        return (PFN_vkVoidFunction)wrap_get_device_proc_addr;
    if (strcmp(name, "vkGetInstanceProcAddr") == 0)
        return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (!g_real_gipa) return NULL;
    PFN_vkVoidFunction fn = g_real_gipa(instance, name);
    if (!fn) dbg("vkwrap: real gipa(NULL=%d,%s)=NULL\n", instance == NULL, name);
    return fn;
}

/* wgpu-native resolves Vulkan through dlopen("libvulkan.so"). Return a handle
   to this proxy library so dlsym() finds our vkGetInstanceProcAddr. Every other
   dlopen forwards with the original caller address so Android linker namespaces
   (vendor HALs) stay intact. */
__attribute__((visibility("default")))
void *dlopen(const char *filename, int flags) {
    if (filename && (strcmp(filename, "libvulkan.so") == 0 ||
                     strcmp(filename, "libvulkan.so.1") == 0)) {
        ensure_self_path();
        void *h = __loader_dlopen(g_self_path, RTLD_NOW | RTLD_NOLOAD, __builtin_return_address(0));
        if (h) return h;
        h = __loader_dlopen(g_self_path, RTLD_NOW | RTLD_LOCAL, __builtin_return_address(0));
        if (h) return h;
    }
    return __loader_dlopen(filename, flags, __builtin_return_address(0));
}
