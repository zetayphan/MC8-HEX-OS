#ifndef MC8_SOLO_AUDIO_WIN14
#define MC8_SOLO_AUDIO_WIN14
/* WinMM x64 ABI. The test shim implements this same boundary on Linux. */
#include <stdint.h>
#include <stddef.h>

typedef uint32_t MMResult14;
typedef struct __attribute__((packed)) {
    uint16_t tag,channels;
    uint32_t rate,bytes_per_sec;
    uint16_t alignment,bits,extra;
} MMFormat14;
typedef struct MMHeader14 {
    int16_t *samples;
    uint32_t bytes,recorded;
    uintptr_t user;
    uint32_t flags,loops;
    struct MMHeader14 *next;
    uintptr_t reserved;
} MMHeader14;
_Static_assert(sizeof(MMFormat14)==18 && offsetof(MMFormat14,alignment)==12 &&
               sizeof(MMHeader14)==48 && offsetof(MMHeader14,flags)==24 &&
               offsetof(MMHeader14,next)==32,"Win64 waveform ABI");

#define MM14API __attribute__((ms_abi))
enum { MM14_DONE=1, MM14_PREPARED=2, MM14_INQUEUE=16 };
#define MM14_MAPPER UINT32_MAX
#define MM14_OPEN(name) extern MM14API MMResult14 name(void **,uint32_t,const MMFormat14 *,uintptr_t,uintptr_t,uint32_t)
#define MM14_OP(name) extern MM14API MMResult14 name(void *)
#define MM14_HEADER(name) extern MM14API MMResult14 name(void *,MMHeader14 *,uint32_t)
MM14_OPEN(waveOutOpen);
MM14_HEADER(waveOutPrepareHeader);
MM14_HEADER(waveOutWrite);
MM14_OP(waveOutReset);
MM14_HEADER(waveOutUnprepareHeader);
MM14_OP(waveOutClose);
MM14_OPEN(waveInOpen);
MM14_HEADER(waveInPrepareHeader);
MM14_HEADER(waveInAddBuffer);
MM14_OP(waveInStart);
MM14_OP(waveInReset);
MM14_HEADER(waveInUnprepareHeader);
MM14_OP(waveInClose);
#undef MM14_OPEN
#undef MM14_OP
#undef MM14_HEADER
#endif
