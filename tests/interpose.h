/* Vulkan entry-point interposition helper for standalone tests (linked with -rdynamic).
 * Include first so _GNU_SOURCE enables RTLD_NEXT. */
#ifndef UMBER_TEST_INTERPOSE_H
#define UMBER_TEST_INTERPOSE_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

static inline void *umber_test_next(const char *name) {
    void *fn = dlsym(RTLD_NEXT, name);
    if (fn == NULL) {
        fprintf(stderr, "no %s behind test interposer\n", name);
        abort();
    }
    return fn;
}

#define REAL(name) ((PFN_##name)umber_test_next(#name))

#endif
