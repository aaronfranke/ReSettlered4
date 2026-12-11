/* COM objects in guest memory, since the game calls through their vtables: +0 the
 * vtable, +4 the host table index; each entry is the magic address of "Interface::Method". */
#include <stdio.h>
#include <string.h>

#include "rt.h"

typedef struct {
    const char *iface;
    uint32_t vtable;
} VTable;

static VTable vtables[32];
static int nvtables;

uint32_t com_vtable(const char *dll, const char *iface, const char *const *methods)
{
    for (int i = 0; i < nvtables; i++)
        if (!strcmp(vtables[i].iface, iface))
            return vtables[i].vtable;
    if (nvtables == (int)(sizeof vtables / sizeof *vtables))
        fatal("more than %d COM interfaces", nvtables);
    size_t n = 0;
    while (methods[n])
        n++;
    uint32_t vt = guest_alloc((uint32_t)(4 * n));
    for (size_t i = 0; i < n; i++) {
        char name[128];
        snprintf(name, sizeof name, "%s::%s", iface, methods[i]);
        WD(vt + 4 * (uint32_t)i, native_address(dll, name, 0));
    }
    vtables[nvtables++] = (VTable){iface, vt};
    return vt;
}

uint32_t com_new(uint32_t vtable, uint32_t index)
{
    uint32_t obj = heap_alloc(process_heap(), 8, true);
    if (!obj)
        fatal("out of guest memory for a COM object");
    WD(obj, vtable);
    WD(obj + 4, index);
    return obj;
}

void com_free(uint32_t obj)
{
    WD(obj, 0);
    heap_free(process_heap(), obj);
}

bool guid_is(uint32_t guid, const uint8_t want[16])
{
    return guid && !memcmp(MEM_PTR(guid), want, 16);
}
