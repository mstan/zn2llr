/* Exercise the production LLE restore bridge with actual owned/child stacks.
 * Section GC removes unrelated trap machinery from this small fixture. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../external/psxrecomp/runtime/src/traps.c"
#include <assert.h>

void *g_exception_owner_fiber;
int g_pending_exception_longjmp;
static int exception_active,secondary_result=-1,restore_requested;
int psx_get_in_exception(void) { return exception_active; }

static void secondary(void *unused) {
    (void)unused;
    secondary_result=psx_scheduler_lle_restore_safe();
    if (restore_requested) {
        assert(secondary_result);
        psx_lle_unwind_for_restore();
    }
    psx_fiber_switch(s_main_fiber);
    abort();
}
int main(void) {
    assert(psx_scheduler_lle_restore_safe());
    s_main_fiber=psx_fiber_convert_thread();
    assert(s_main_fiber && psx_fiber_current()==s_main_fiber);
    assert(psx_scheduler_lle_restore_safe());
    psx_fiber_t child=psx_fiber_create(128u*1024u,secondary,NULL);
    assert(child);
    psx_fiber_switch(child);
    assert(secondary_result==0); /* Unknown secondary stack is never eligible. */
    psx_fiber_destroy(child);
    s_host_threads[0].used=s_host_threads[0].owned=1;
    assert(!psx_scheduler_lle_restore_safe());
    s_host_threads[0].closed=1;
    assert(psx_scheduler_lle_restore_safe());
    s_host_threads[0].closed=0;
    s_host_threads[0].context_saved=1;
    assert(psx_scheduler_lle_restore_safe());
    exception_active=1;
    assert(!psx_scheduler_lle_restore_safe());
    exception_active=0;
    g_pending_exception_longjmp=1;
    assert(!psx_scheduler_lle_restore_safe());
    g_pending_exception_longjmp=0;
    memset(s_host_threads,0,sizeof s_host_threads);
    child=psx_fiber_create(128u*1024u,secondary,NULL);
    assert(child);
    s_host_threads[0].used=1;
    s_host_threads[0].fiber=s_main_fiber;
    s_host_threads[0].context_saved=1;
    s_host_threads[1].used=s_host_threads[1].owned=1;
    s_host_threads[1].fiber=child;
    s_host_threads[2]=s_host_threads[1]; /* Retire a shared continuation once. */
    restore_requested=1;
    if (!setjmp(g_scheduler_jmpbuf)) {
        psx_fiber_switch(child);
        assert(s_lle_restore_pending);
        /* Same first action as the production switch-return boundary. */
        psx_lle_finish_restore();
        abort();
    }
    assert(psx_fiber_current()==s_main_fiber && !s_lle_restore_pending);
    for (unsigned i=0;i<32;++i) assert(!s_host_threads[i].used);
    assert(psx_scheduler_lle_restore_safe());
    if (!setjmp(g_scheduler_jmpbuf)) psx_lle_unwind_for_restore();
    assert(psx_fiber_current()==s_main_fiber);
    puts("LLE restore validates guest contexts, bounces to the owning stack and retires secondary fibers");
    return 0;
}
