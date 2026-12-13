# Core memory

Link `ladybyte::core` and include `<ladybyte/core/memory.h>`. The API lives in
`ladybyte::core::memory`. No global allocation function is replaced.
See the [generated declarations](../reference/api.md) for individual signatures.

## Choose a lifetime

| Resource | Typical use | Reclamation |
| --- | --- | --- |
| `System` | General storage, PMR containers and shared objects | Individual release through the standard new/delete resource |
| `Arena` | One load or conversion pass | Individual release invalidates the block. Only reset recovers capacity. |
| `Frame` | Transient frame data | Call `nextFrame()` after the last consumer finishes |
| `Stack` | Strictly nested temporary storage | Release the most recent block first |
| `Pool` | Repeated allocations up to a known block size and alignment | Return any live block to the free list |
| `scratch()` | One thread's temporary workspace | One MiB arena per calling thread, reclaimed on reset or thread exit |

```cpp
#include <ladybyte/core/memory.h>

void processFrame() {
    using namespace ladybyte::core::memory;
    using namespace ladybyte::core::memory::literals;
    System system;
    Frame frame(system, 64_KiB);
    {
        Buffer bytes(&frame);
        bytes.resize(256);
        View writable(bytes);
        secureZero(writable.data(), writable.size());
    }
    frame.nextFrame();
}
```

Declare upstream allocators first. Fixed-capacity resources borrow an
arbitrary-order upstream for their entire lifetime. Construction can throw
on invalid parameters or exhaustion. Arena records, padding and red zones
consume capacity. Pool metadata uses a second allocation. Arena allocation
and stack pop take constant time. Individual arena releases scan records.
Native pool allocation and release use constant time. Resetting a pool visits
all slots. Instrumentation may also touch the entire reset region.

Destroy objects and all PMR containers before resetting, reusing or destroying
their storage. Reset never runs destructors. Keep scratch pointers on the
originating thread and coordinate resets across nested calls. `Temporary`
releases a scoped raw block. Use it with a stack for immediate capacity reuse.
A stack rejects out-of-order frees, so avoid growing containers on it.

## Bytes and ownership

- `memcpy`, `memmove`, `memset` and `memcmp` retain their standard contracts.
  Use `memmove` for overlap. `zero` clears bytes and `secureZero` uses volatile
  writes. Neither clears copies elsewhere.
- Check `checkedAdd`, `checkedMultiply` and `alignUp` for an empty result.
  `validAlignment` accepts nonzero powers of two. `aligned` checks an address.
  Import `literals` for `_KiB`, `_MiB` and `_GiB`.
- `tryAllocate` returns null on failure. A successful zero-byte allocation
  still requires release. Pass the original resource, size and alignment to
  `release`. Invalid arguments to the untracked system backend can cause
  undefined behavior. Use a context for validation.
- `resize` requires a valid live block and the correct old size. It allocates
  before copying and releasing, so budget for both blocks. Failure preserves
  the original for nonzero requests. Size zero requests release. Live stack
  blocks cannot grow this way. Only relocate byte data this way.
- Every allocator is a PMR resource with identity equality. Standard
  `allocate` throws `std::bad_alloc` on failure. Use
  `std::pmr::polymorphic_allocator<T>` for standard allocator-aware code,
  including `new_object` and `delete_object`. `Buffer` owns bytes while
  `View` and `ConstView` borrow them.
- `makeUnique<T>` and `makeShared<T>` manage construction and destruction.
  Keep the resource alive through the last `Weak<T>` reference.
  `Intrusive<T>` embeds a strong count alongside a value in one node.
  Different handles may share its atomic count. Synchronize value access
  separately and ensure the final thread may release the node.
- `core::HandleMap<T>` manages generation-checked handles through a PMR
  resource. `memory::Resources<T>` uses the same implementation with a
  Ladybyte allocator. `get` returns a borrowed pointer or null for a stale
  generation. Handles belong to their issuing table.

## Track a subsystem

```cpp
#include <ladybyte/core/memory.h>

void loadAssets() {
    using namespace ladybyte::core::memory;
    Context memory({.capacity = 512, .quarantine = 8});
    auto &assets = memory.bind(Tag::Assets);
#if LADYBYTE_MEMORY_BUDGETS
    memory.limits(Tag::Assets, 4 * MiB, 8 * MiB);
#endif
    auto mark = memory.checkpoint();
    {
        auto object = makeUnique<int>(assets, 42);
        Allocation records[8];
        auto live = memory.snapshot(records, mark);
        // Only the first min(live, 8) records are populated.
        (void)live;
    }
    memory.shutdown();
}
```

Each context owns a system backend and 64 channels. Use named tags or assign
application values from `Tag::Custom` through 63. Bind a borrowed pool or
system backend before first use with `bind(tag, &backend)`. Keep allocator
graphs acyclic. A channel can fund a whole arena, in which case its counters
describe the backing allocation. Direct channel-to-channel binding is rejected.

System and context operations including statistics are serialized. A context
protects a borrowed pool only when all accesses go through that context.
Synchronize all other resources externally, including reads of their counters.
By default channels allow cross-thread release. Set `Config::crossThread` to
false to reject releases by other thread IDs. Join workers and destroy owners
before `shutdown()`. Shutdown rejects future allocations, reports the number
of live blocks, emits leak events and reclaims storage. Destruction also calls
shutdown. No operation may race destruction.

### Debugging and pressure

Set `Config::report` to a nonthrowing callback taking an event, allocation
record and `Config::user` pointer. Callbacks run under the context lock.
Use preallocated storage and never reenter the context. The record reference
expires on return. No reporter is installed by default.

The context preallocates a fixed table at construction, even with optional
diagnostics off. Default capacity is 1024 concurrent allocations. Full tables
fail allocations. Free and snapshot can scan the whole table. Quarantine
retains released blocks up to the configured count and evicts the oldest
under pressure. Double-free history expires on record reuse. A reused address
cannot distinguish a stale raw pointer. A different channel in the same context
reports a wrong allocator. A foreign context reports an invalid pointer.

Use `checkpoint` and `snapshot` around a suspected leak. Snapshots copy live
records newer than the checkpoint and return the total match count. Direct
`tryAllocate` calls capture caller locations when tracking is enabled. PMR
calls identify the adapter. Stack capture records up to 16 native addresses
for offline symbolization. Guard failures report the damaged edge on release.
Fill bytes are 0xCD on allocation and 0xDD on release. Sanitizers may trap
earlier.

Budgets count requested live bytes. A successful allocation above the soft
limit emits a pressure event. A hard-limit violation fails before allocation.
Calling `limits` without budget support throws `std::logic_error`.
`failAfter(n)` permits n more successes before deterministic failure.
Pass `SIZE_MAX` to disable injection. `Failure::Terminate` terminates after
reporting a failure. The default raw API returns null.

### Profiling

Use `stats()` for current and peak bytes, active blocks, cumulative successes,
releases and failures. Reserved and committed report storage obtained by the
allocator, with no estimate of physical residency. System reports requested
bytes. Context storage includes retained blocks. `metadata` counts explicit
management storage and `unused` measures padding, block slack and unreclaimed
arena bytes. The system heap exposes no portable external fragmentation metric.
Uniform pool blocks are interchangeable and linear resources have one free tail.

With profiling enabled, `profile(tag)` includes total and longest completed
lifetimes. Divide total duration by normal releases before shutdown for a
mean. `threadStats()` credits successful allocations and frees to the allocating
thread. The table retains up to capacity distinct thread IDs, which the OS may
reuse. Additional IDs contribute only to aggregate totals. Forward allocation
and release events to a bounded queue for editor or profiler integration.

## Platform pages

Use `ladybyte::core::system::memoryInfo()` for optional system estimates. Check
`pageInfo()` before using `Pages`. Reserve a nonempty page multiple, commit
before access, and pass page-aligned offsets and lengths within the reservation.
Check every boolean result. Release unmaps the entire reservation. Destruction
also attempts release. Synchronize page operations and users of the mapping.

| Target | Semantics |
| --- | --- |
| Windows | VirtualAlloc reserve and commit, VirtualProtect and VirtualFree. Reservation granularity can exceed page size. |
| Linux, Android, macOS, iOS | Anonymous private mapping. Commit enables read/write access on demand. Decommit removes access and requests discard with MADV_DONTNEED. If advice fails, access may already be disabled. Never assume zero contents after recommit. |
| WebAssembly | Linear memory has 64 KiB pages. Independent reservation, protection, commitment and decommitment are unavailable and return false. |

## Build and verification

```sh
cmake --preset memory
cmake --build --preset memory
ctest --preset memory
```

Replace `memory` in all three commands with `asan`, `asan-system`, `ubsan`,
`tsan`, `lsan`, `msan` or `hwasan` on compatible hosts. The two ASan presets
include UBSan. Isolated tests verify the ASan error class for reset, release
and overflow. Native mode poisons custom storage. System-backed mode keeps
capacity accounting but obtains each payload separately from the upstream.
Use a system upstream for those tests. HWASan selects separate allocations.
MSan requires instrumented dependencies. Compiler and runtime link probes
cannot verify target hardware or runtime availability.

All `LADYBYTE_MEMORY_` switches default off. The memory preset enables
`TRACKING` (source locations), `GUARDS`, `QUARANTINE`, `FILL`, `PROFILING`
and `BUDGETS`. Enable `STACKTRACE` separately and set `Config::stackTrace`.
Other runtime controls are in `Config`. Use the exported CMake target so
consumers share the same definitions and sanitizer flags.

- Set `LADYBYTE_SANITIZERS` to a comma-separated compiler sanitizer list.
  `LADYBYTE_MEMORY_SYSTEM_BACKED` selects separate payloads.
- Enable `VALGRIND` with Memcheck headers installed. Run the tests under
  `valgrind --error-exitcode=1` in a separate build.
- `ANALYSIS` runs clang-tidy. `FUZZ` requires libFuzzer and builds
  `memory-fuzz`. Run with `-runs=10000` for a short check.
- `BENCHMARK` builds `memory-bench`. Use Release without instrumentation.
  Each case allocates 64 blocks of 32 bytes per batch for 10,000 batches,
  then resets the arena or releases in reverse order. Compare repeated runs
  on the same host. These timings exclude object construction and contention.

One local macOS arm64 Release run with Apple Clang 21 and the memory preset
measured 49.90 ns per object for System, 5.71 for Arena with bulk reset,
6.78 for Pool and 10.34 for Stack. The benchmark uses the resources directly,
without a context. Treat this single sample as a starting point for local
comparisons. It does not establish a performance guarantee.
