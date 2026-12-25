// The few SDK functions that ELSA uses. They are exported by the game's own copy of the SDK.
#pragma once
#include <cstdint>
#include <cstddef>
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t; using s8 = int8_t; using s16 = int16_t; using s32 = int32_t; using s64 = int64_t; using f32 = float;
using Result = u32;
#ifdef ELSA_HOST
#include "../tests/host.hpp"
#endif
extern "C" {
void* memcpy(void*, const void*, size_t); void* memset(void*, int, size_t); void* memmove(void*, const void*, size_t); int memcmp(const void*, const void*, size_t);
size_t strlen(const char*); int strcmp(const char*, const char*); int strncmp(const char*, const char*, size_t);
void* nvnBootstrapLoader(const char*); u64 nnosGetSystemTick();
}
namespace nn::fs {
struct FileHandle { void* h; }; struct DirectoryHandle { void* h; }; struct WriteOption { int flags; };
enum DirectoryEntryType { DirectoryEntryType_Directory, DirectoryEntryType_File };
struct DirectoryEntry { char name[0x301]; u8 r0[3]; s8 type; u8 r1[3]; s64 size; };
static_assert(sizeof(DirectoryEntry) == 0x310);
Result MountSdCardForDebug(const char*); Result MountRom(const char*, void*, size_t);
Result OpenFile(FileHandle*, const char*, int); void CloseFile(FileHandle); Result GetFileSize(long*, FileHandle);
Result ReadFile(FileHandle, long, void*, size_t); Result WriteFile(FileHandle, long, const void*, size_t, const WriteOption&);
Result CreateFile(const char*, long); Result DeleteFile(const char*); Result DeleteDirectory(const char*); Result SetFileSize(FileHandle, long); Result CreateDirectory(const char*);
Result RenameFile(const char*, const char*); Result RenameDirectory(const char*, const char*);
Result OpenDirectory(DirectoryHandle*, const char*, int); Result ReadDirectory(long*, DirectoryEntry*, DirectoryHandle, long); void CloseDirectory(DirectoryHandle);
Result GetEntryType(DirectoryEntryType*, const char*);
}
namespace nn::mii {                                                      // one Mii of the console: 0x58 bytes of look and name, and where it comes from
struct CharInfoElement { u8 id[16]; char16_t name[11]; u8 b[0x5c - 0x26]; }; static_assert(sizeof(CharInfoElement) == 0x5c);
struct Database { Result Get(int* count, CharInfoElement* out, int room, int source); };      // source 1 = the Miis saved on the console. ELSA only reads them
}
namespace nn { struct TimeSpan { s64 ns; }; }
namespace nn::os {
struct alignas(16) ThreadType { u8 b[0x400]; };
Result CreateThread(ThreadType*, void (*)(void*), void*, void*, size_t, int); void StartThread(ThreadType*); void SleepThread(nn::TimeSpan);
struct MutexType; void UnlockMutex(MutexType*);
}
namespace nn::hid {
struct NpadState { s64 number; u64 buttons; s32 lx, ly, rx, ry; u32 attr, pad; };       // the same 0x28 bytes for every style
static_assert(sizeof(NpadState) == 0x28);
struct NpadFullKeyState : NpadState {}; struct NpadHandheldState : NpadState {}; struct NpadJoyDualState : NpadState {}; struct NpadJoyLeftState : NpadState {}; struct NpadJoyRightState : NpadState {};
int GetNpadStates(NpadFullKeyState*, int, const u32&); int GetNpadStates(NpadHandheldState*, int, const u32&); int GetNpadStates(NpadJoyDualState*, int, const u32&);
int GetNpadStates(NpadJoyLeftState*, int, const u32&); int GetNpadStates(NpadJoyRightState*, int, const u32&);
struct NpadStyleTag; }
namespace nn::util { template <int N, class T> struct BitFlagSet { u32 bits; }; }
namespace nn::hid {
using NpadStyleSet = nn::util::BitFlagSet<32, NpadStyleTag>;                           // 1 Pro Controller, 2 handheld, 4 pair, 8 left, 0x10 right Joy-Con
NpadStyleSet GetNpadStyleSet(const u32&); void SetSupportedNpadStyleSet(NpadStyleSet);
struct SixAxisSensorHandle { u32 v; };
struct SixAxisSensorState { s64 deltaTime, number; f32 acc[3], gyro[3], angle[3], dir[3][3]; u32 attr, pad; };
static_assert(sizeof(SixAxisSensorState) == 0x60);
int GetSixAxisSensorHandles(SixAxisSensorHandle*, int, const u32&, NpadStyleSet); void StartSixAxisSensor(const SixAxisSensorHandle&); int GetSixAxisSensorStates(SixAxisSensorState*, int, const SixAxisSensorHandle&);
bool IsSixAxisSensorDeviceNewlyAssigned(const SixAxisSensorHandle&); bool IsFirmwareUpdateAvailableForSixAxisSensor(const SixAxisSensorHandle&);
struct ControllerSupportArg { s8 least, most; bool takeOver, leftJustify, dual, single; }; struct ControllerSupportResultInfo { s8 players; u8 r[3]; u32 selected; };
Result ShowControllerSupport(ControllerSupportResultInfo*, const ControllerSupportArg&);
struct NpadControllerColor { u8 main[4], sub[4]; }; Result GetNpadControllerColor(NpadControllerColor*, const u32&); Result GetNpadControllerColor(NpadControllerColor*, NpadControllerColor*, const u32&);
}
