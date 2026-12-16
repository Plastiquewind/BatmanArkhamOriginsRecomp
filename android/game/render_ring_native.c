/* UE3's render command ring (FRingBuffer at 0x18D4914) between the game thread, which writes commands, and the
 * rendering thread, which runs them. The ring has no lock and counts on x86's store order: the writer builds a
 * command, then Commit stores the new write pointer; the reader loads the write pointer, then reads the command.
 * ARM may make those stores visible in the other order, and on a Snapdragon 8 Gen 2 (Adreno 740) the rendering
 * thread (sub_005C8270) loaded a command whose vtable was still zero and read guest address 4 (GitHub issue 1:
 * the first fight in the prison). The wraps add the ordering x86 gives for free:
 *   sub_004172C0  AllocationContext constructor: reads the read pointer      -> acquire after
 *   sub_00416990  AllocationContext::Commit: stores the write pointer         -> release before
 *   sub_004169E0  BeginRead: reads the write pointer, returns the command     -> acquire after
 *   sub_00417330  FinishRead: stores the read pointer after the command ran   -> release before
 * No caller shares a translation unit with these bodies, so the linker's --wrap reaches every call. */
#include "host.h"

extern void __real_sub_004172C0(void), __real_sub_00416990(void), __real_sub_004169E0(void),
    __real_sub_00417330(void);
void __wrap_sub_004172C0(void);
void __wrap_sub_00416990(void);
void __wrap_sub_004169E0(void);
void __wrap_sub_00417330(void);

void __wrap_sub_004172C0(void) { __real_sub_004172C0(); __atomic_thread_fence(__ATOMIC_ACQUIRE); }
void __wrap_sub_00416990(void) { __atomic_thread_fence(__ATOMIC_RELEASE); __real_sub_00416990(); }
void __wrap_sub_004169E0(void) { __real_sub_004169E0(); __atomic_thread_fence(__ATOMIC_ACQUIRE); }
void __wrap_sub_00417330(void) { __atomic_thread_fence(__ATOMIC_RELEASE); __real_sub_00417330(); }
