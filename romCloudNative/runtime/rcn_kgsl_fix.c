// RomCloud Native : correction de l'attente sans fin de Turnip sur KGSL (noyau des GPU Adreno d'Android).
//
// Turnip (tu_knl_kgsl.cc, wait_timestamp_safe) traduit une question « fini ? » (délai nul : état d'une
// fence ou d'un sémaphore, et le ménage de ses timelines émulées, vk_sync_timeline_gc_locked, à chaque
// soumission) en IOCTL_KGSL_DEVICE_WAITTIMESTAMP_CTXTID avec timeout = 0 ; or le noyau prend 0 pour une
// attente SANS FIN (adreno_drawctxt_wait : « If timeout is 0, wait forever »). Chaque soumission de DXVK
// attendait ainsi la fin du travail précédent du GPU (profileur : dxvk-submit dans wait_timestamp_safe).
//
// Correction : l'import « ioctl » du pilote chargé est remplacé (table des adresses, GOT) par une
// fonction qui répond à ces attentes à délai nul par une lecture du dernier horodatage fini
// (IOCTL_KGSL_CMDSTREAM_READTIMESTAMP_CTXTID, sans attente) ; tout le reste va au noyau tel quel.
// Activée par RCN_KGSL_FIX=1 seulement : dans DXVK ces attentes sont sur le fil dxvk-submit, à part du jeu ;
// Skyrim en jeu (960x540) n'a pas changé de vitesse avec (56/47 contre 55,5/50 images/s, deux passes
// alternées, téléphone qui chauffe), alors qu'elle était bien active (≈ 20 000 questions répondues en
// 100 s, dont 14 000 sur un travail pas fini, qui auraient attendu).
#include "rcn_vulkan.h"

#if defined(__ANDROID__) && defined(__aarch64__)
#include <elf.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#define KGSL_IOC_TYPE 0x09
struct kgsl_device_waittimestamp_ctxtid {
    unsigned int context_id;
    unsigned int timestamp;
    unsigned int timeout;
};
struct kgsl_cmdstream_readtimestamp_ctxtid {
    unsigned int context_id;
    unsigned int type;
    unsigned int timestamp;
};
#define IOCTL_KGSL_DEVICE_WAITTIMESTAMP_CTXTID _IOW(KGSL_IOC_TYPE, 0x7, struct kgsl_device_waittimestamp_ctxtid)
#define IOCTL_KGSL_CMDSTREAM_READTIMESTAMP_CTXTID _IOWR(KGSL_IOC_TYPE, 0x16, struct kgsl_cmdstream_readtimestamp_ctxtid)
#define KGSL_TIMESTAMP_RETIRED 2

static unsigned long long fix_polls, fix_pending;

static int kgsl_ioctl(int fd, unsigned long request, void *arg) {
    if (request == IOCTL_KGSL_DEVICE_WAITTIMESTAMP_CTXTID && arg) {
        struct kgsl_device_waittimestamp_ctxtid *w = arg;
        if (w->timeout == 0) {
            // Question sans attente : horodatage fini (« retired ») comparé à celui demandé (sur 32 bits,
            // avec retour à zéro).
            struct kgsl_cmdstream_readtimestamp_ctxtid r = {.context_id = w->context_id, .type = KGSL_TIMESTAMP_RETIRED};
            if (syscall(__NR_ioctl, fd, IOCTL_KGSL_CMDSTREAM_READTIMESTAMP_CTXTID, &r) == 0) {
                __atomic_fetch_add(&fix_polls, 1, __ATOMIC_RELAXED);
                if ((int32_t)(r.timestamp - w->timestamp) >= 0) return 0;
                __atomic_fetch_add(&fix_pending, 1, __ATOMIC_RELAXED);
                errno = ETIMEDOUT;
                return -1;
            }
        }
    }
    return (int)syscall(__NR_ioctl, fd, request, arg);
}

// Début du fichier `path` en mémoire (projection de décalage 0), ou 0. Reconnu par son inode : le chemin
// affiché peut différer (/data/data/… pour /data/user/0/…).
static uintptr_t mapped_base(const char *path) {
    struct stat st;
    if (stat(path, &st)) return 0;
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps) return 0;
    char line[1024];
    uintptr_t base = 0;
    while (!base && fgets(line, sizeof line, maps)) {
        unsigned long start, offset, inode;
        if (sscanf(line, "%lx-%*lx %*s %lx %*s %lu", &start, &offset, &inode) == 3 && offset == 0 && inode == (unsigned long)st.st_ino) base = start;
    }
    fclose(maps);
    return base;
}

// Remplace les adresses de « ioctl » importées par le module chargé en `base` ; rend leur nombre.
static int patch_module(uintptr_t base) {
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)base;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) || eh->e_ident[EI_CLASS] != ELFCLASS64) return 0;
    const Elf64_Phdr *ph = (const Elf64_Phdr *)(base + eh->e_phoff);
    uintptr_t bias = base;
    int bias_set = 0;
    const Elf64_Dyn *dyn = NULL;
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD && !bias_set) bias = base - (ph[i].p_vaddr & ~(uintptr_t)0xFFF), bias_set = 1;
        if (ph[i].p_type == PT_DYNAMIC) dyn = (const Elf64_Dyn *)(uintptr_t)ph[i].p_vaddr;
    }
    if (!dyn) return 0;
    dyn = (const Elf64_Dyn *)((uintptr_t)dyn + bias);
    const Elf64_Sym *symtab = NULL;
    const char *strtab = NULL;
    const Elf64_Rela *tables[2] = {NULL, NULL};
    size_t sizes[2] = {0, 0};
    // Adresses de .dynamic : non relogées par l'éditeur de liens d'Android (ajout du décalage au besoin).
#define ADDR(v) ((uintptr_t)(v) < bias ? (uintptr_t)(v) + bias : (uintptr_t)(v))
    for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; d++) {
        switch (d->d_tag) {
        case DT_SYMTAB: symtab = (const Elf64_Sym *)ADDR(d->d_un.d_ptr); break;
        case DT_STRTAB: strtab = (const char *)ADDR(d->d_un.d_ptr); break;
        case DT_JMPREL: tables[0] = (const Elf64_Rela *)ADDR(d->d_un.d_ptr); break;
        case DT_PLTRELSZ: sizes[0] = d->d_un.d_val; break;
        case DT_RELA: tables[1] = (const Elf64_Rela *)ADDR(d->d_un.d_ptr); break;
        case DT_RELASZ: sizes[1] = d->d_un.d_val; break;
        }
    }
#undef ADDR
    if (!symtab || !strtab) return 0;
    int patched = 0;
    long page = sysconf(_SC_PAGESIZE);
    for (int t = 0; t < 2; t++) {
        if (!tables[t]) continue;
        for (size_t i = 0; i < sizes[t] / sizeof(Elf64_Rela); i++) {
            const Elf64_Rela *r = &tables[t][i];
            uint32_t type = ELF64_R_TYPE(r->r_info);
            if (type != R_AARCH64_JUMP_SLOT && type != R_AARCH64_GLOB_DAT) continue;
            const Elf64_Sym *s = &symtab[ELF64_R_SYM(r->r_info)];
            if (strcmp(strtab + s->st_name, "ioctl")) continue;
            void **slot = (void **)(bias + r->r_offset);
            uintptr_t pg = (uintptr_t)slot & ~(uintptr_t)(page - 1);
            if (mprotect((void *)pg, (size_t)page, PROT_READ | PROT_WRITE)) continue;
            *slot = (void *)kgsl_ioctl;
            mprotect((void *)pg, (size_t)page, PROT_READ);
            patched++;
        }
    }
    return patched;
}

int rcn_kgsl_fix(const char *driver_path) {
    static char done[512];
    if (!driver_path || !*driver_path) return 0;
    const char *env = getenv("RCN_KGSL_FIX");
    if (!env || strcmp(env, "1")) return 0;
    if (!strcmp(done, driver_path)) return 1;
    uintptr_t base = mapped_base(driver_path);
    if (!base) return 0;
    int n = patch_module(base);
    if (n > 0) snprintf(done, sizeof done, "%s", driver_path);
    return n;
}

void rcn_kgsl_fix_stats(unsigned long long *polls, unsigned long long *pending) {
    *polls = __atomic_load_n(&fix_polls, __ATOMIC_RELAXED);
    *pending = __atomic_load_n(&fix_pending, __ATOMIC_RELAXED);
}
#else
int rcn_kgsl_fix(const char *driver_path) {
    (void)driver_path;
    return 0;
}
void rcn_kgsl_fix_stats(unsigned long long *polls, unsigned long long *pending) {
    *polls = *pending = 0;
}
#endif
