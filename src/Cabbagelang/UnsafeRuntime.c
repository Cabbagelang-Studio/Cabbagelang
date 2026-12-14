// MIT License
//
// Copyright (c) 2027 Cabbagelang Studio
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif

#include <Cabbagelang/UnsafeABI.h>
#include <ffi.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <process.h>
#  include <time.h>
#else
#  include <dlfcn.h>
#endif

typedef struct CBGGeneric {
    uint64_t type_id;
    uint64_t data_address;
    void* unused;
} CBGGeneric;

typedef struct CBGArray {
    uint64_t total;
    void* data;
    int32_t size;
    int32_t capacity;
    int32_t elem_size;
} CBGArray;

typedef struct CBGRefer {
    uint64_t total;
    uint64_t value_type;
    void* slot;

    void* array;
    int32_t index;
    void* buffer;

    int64_t slot_size;
} CBGRefer;

typedef struct CBGString {
    uint64_t total;
    char* data;
    int32_t length;
} CBGString;

typedef struct CBGTypeNode {
    ffi_type ffi;
    ffi_type** elements;
    struct CBGTypeNode** children;
    size_t count;
    const CBGArray* source_array;
} CBGTypeNode;

typedef struct CBGTypeList {
    CBGTypeNode** items;
    size_t count;
    size_t capacity;
} CBGTypeList;

static void* cbg_generic_data(const CBGGeneric* value) {
    return value ? (void*)(uintptr_t)value->data_address : NULL;
}

static const CBGGeneric* cbg_array_at(const CBGArray* array, size_t index) {
    if (!array || !array->data || array->elem_size < (int32_t)sizeof(CBGGeneric)) return NULL;
    return (const CBGGeneric*)((const unsigned char*)array->data + index * (size_t)array->elem_size);
}

static int cbg_type_list_push(CBGTypeList* list, CBGTypeNode* node) {
    if (list->count == list->capacity) {
        size_t next = list->capacity ? list->capacity * 2 : 8;
        CBGTypeNode** items = (CBGTypeNode**)realloc(list->items, next * sizeof(*items));
        if (!items) return 0;
        list->items = items;
        list->capacity = next;
    }
    list->items[list->count++] = node;
    return 1;
}

static void cbg_free_type_list(CBGTypeList* list) {
    size_t i;
    for (i = 0; i < list->count; ++i) {
        CBGTypeNode* node = list->items[i];
        if (!node) continue;
        free(node->elements);
        free(node->children);
        free(node);
    }
    free(list->items);
    memset(list, 0, sizeof(*list));
}

static int cbg_read_u64(const CBGGeneric* value, uint64_t* out) {
    void* data;
    if (!value || !out || !(data = cbg_generic_data(value))) return 0;
    switch (value->type_id) {
        case CBG_TYPE_ID_INT: {
            int32_t v; memcpy(&v, data, sizeof(v)); *out = (uint64_t)(int64_t)v; return 1;
        }
        case CBG_TYPE_ID_SHORT: {
            int16_t v; memcpy(&v, data, sizeof(v)); *out = (uint64_t)(int64_t)v; return 1;
        }
        case CBG_TYPE_ID_CHAR: {
            int8_t v; memcpy(&v, data, sizeof(v)); *out = (uint64_t)(int64_t)v; return 1;
        }
        case CBG_TYPE_ID_BYTE: {
            uint8_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1;
        }
        case CBG_TYPE_ID_BOOL: {
            uint8_t v = 0; memcpy(&v, data, sizeof(v)); *out = v != 0; return 1;
        }
        case CBG_TYPE_ID_LONG:
        case CBG_TYPE_ID_UINT:
        case CBG_TYPE_ID_USHORT:
        case CBG_TYPE_ID_ULONG:
        case CBG_CTYPE_POINTER: {
            uint64_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1;
        }
        default: return 0;
    }
}

static int cbg_read_number(const CBGGeneric* value, long double* out) {
    void* data;
    if (!value || !out || !(data = cbg_generic_data(value))) return 0;
    switch (value->type_id) {
        case CBG_TYPE_ID_INT: { int32_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_SHORT: { int16_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_LONG: { int64_t v; memcpy(&v, data, sizeof(v)); *out = (long double)v; return 1; }
        case CBG_TYPE_ID_FLOAT: { float v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_DOUBLE: { double v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_CHAR: { int8_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_BYTE: { uint8_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_BOOL: { uint8_t v = 0; memcpy(&v, data, sizeof(v)); *out = v != 0; return 1; }
        case CBG_TYPE_ID_UINT: { uint32_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_USHORT: { uint16_t v; memcpy(&v, data, sizeof(v)); *out = v; return 1; }
        case CBG_TYPE_ID_ULONG: { uint64_t v; memcpy(&v, data, sizeof(v)); *out = (long double)v; return 1; }
        default: return 0;
    }
}

static ffi_type* cbg_scalar_ffi_type(uint64_t descriptor) {
    switch (descriptor) {
        case CBG_TYPE_ID_INT: return &ffi_type_sint32;
        case CBG_TYPE_ID_SHORT: return &ffi_type_sint16;
        case CBG_TYPE_ID_LONG: return &ffi_type_sint64;
        case CBG_TYPE_ID_FLOAT: return &ffi_type_float;
        case CBG_TYPE_ID_DOUBLE: return &ffi_type_double;
        case CBG_TYPE_ID_CHAR: return &ffi_type_sint8;
        case CBG_TYPE_ID_BYTE: return &ffi_type_uint8;
        case CBG_TYPE_ID_BOOL: return &ffi_type_uint8;
        case CBG_TYPE_ID_UINT: return &ffi_type_uint32;
        case CBG_TYPE_ID_USHORT: return &ffi_type_uint16;
        case CBG_TYPE_ID_ULONG: return &ffi_type_uint64;
        case CBG_CTYPE_POINTER: return &ffi_type_pointer;
        case CBG_CTYPE_C_LONG: return &ffi_type_slong;
        case CBG_CTYPE_C_ULONG: return &ffi_type_ulong;
        case CBG_CTYPE_SIZE:
            return sizeof(size_t) == sizeof(uint32_t) ? &ffi_type_uint32 : &ffi_type_uint64;
        case CBG_CTYPE_C_CHAR:
            return CHAR_MIN < 0 ? &ffi_type_sint8 : &ffi_type_uint8;
        default: return NULL;
    }
}

static ffi_type* cbg_build_ffi_type(uint64_t descriptor,
                                    const CBGGeneric* value,
                                    CBGTypeList* owned,
                                    CBGTypeNode** out_node);

static ffi_type* cbg_build_struct_type(const CBGGeneric* value,
                                       CBGTypeList* owned,
                                       CBGTypeNode** out_node) {
    CBGArray* array;
    CBGTypeNode* node;
    int32_t i;

    if (!value || value->type_id != CBG_TYPE_ID_ARRAY || !(array = (CBGArray*)cbg_generic_data(value))) {
        errno = EINVAL;
        return NULL;
    }
    if (array->size <= 0 || (array->size & 1) != 0 || array->elem_size < (int32_t)sizeof(CBGGeneric) ||
        (array->size != 0 && !array->data)) {
        errno = EINVAL;
        return NULL;
    }

    node = (CBGTypeNode*)calloc(1, sizeof(*node));
    if (!node) { errno = ENOMEM; return NULL; }
    node->count = (size_t)array->size / 2;
    node->source_array = array;
    node->elements = (ffi_type**)calloc(node->count + 1, sizeof(*node->elements));
    node->children = (CBGTypeNode**)calloc(node->count ? node->count : 1, sizeof(*node->children));
    if (!node->elements || !node->children || !cbg_type_list_push(owned, node)) {
        free(node->elements); free(node->children); free(node); errno = ENOMEM; return NULL;
    }

    for (i = 0; i < array->size; i += 2) {
        const CBGGeneric* descriptor_value = cbg_array_at(array, (size_t)i);
        const CBGGeneric* field_value = cbg_array_at(array, (size_t)i + 1);
        uint64_t field_descriptor;
        size_t index = (size_t)i / 2;
        if (!descriptor_value || !field_value || descriptor_value->type_id != CBG_TYPE_ID_LONG ||
            !cbg_read_u64(descriptor_value, &field_descriptor)) {
            errno = EINVAL;
            return NULL;
        }
        node->elements[index] = cbg_build_ffi_type(field_descriptor, field_value, owned, &node->children[index]);
        if (!node->elements[index]) return NULL;
    }

    node->ffi.size = 0;
    node->ffi.alignment = 0;
    node->ffi.type = FFI_TYPE_STRUCT;
    node->ffi.elements = node->elements;
    *out_node = node;
    return &node->ffi;
}

static ffi_type* cbg_build_ffi_type(uint64_t descriptor,
                                    const CBGGeneric* value,
                                    CBGTypeList* owned,
                                    CBGTypeNode** out_node) {
    if (out_node) *out_node = NULL;
    if (descriptor == CBG_CTYPE_STRUCT)
        return cbg_build_struct_type(value, owned, out_node);
    if (descriptor == CBG_CTYPE_POINTER || cbg_scalar_ffi_type(descriptor))
        return cbg_scalar_ffi_type(descriptor);
    errno = EINVAL;
    return NULL;
}

static int cbg_write_pointer(void* destination, const CBGGeneric* value) {
    void* pointer = NULL;
    if (!value || value->type_id == 0) {
        memcpy(destination, &pointer, sizeof(pointer));
        return 1;
    }

    void* data = cbg_generic_data(value);
    if (!data) { errno = EINVAL; return 0; }

    if (value->type_id == CBG_TYPE_ID_REFER) {
        CBGRefer* reference = (CBGRefer*)data;
        pointer = reference->slot;
    } else if (value->type_id == CBG_TYPE_ID_STRING) {
        CBGString* string = (CBGString*)data;
        pointer = string->data;
    } else if (value->type_id == CBG_TYPE_ID_LONG || value->type_id == CBG_TYPE_ID_INT ||
               value->type_id == CBG_TYPE_ID_SHORT || value->type_id == CBG_TYPE_ID_CHAR ||
               value->type_id == CBG_TYPE_ID_BYTE || value->type_id == CBG_TYPE_ID_ULONG ||
               value->type_id == CBG_TYPE_ID_UINT || value->type_id == CBG_TYPE_ID_USHORT) {
        uint64_t raw;
        if (!cbg_read_u64(value, &raw)) { errno = EINVAL; return 0; }
        pointer = (void*)(uintptr_t)raw;
    } else {

        errno = EINVAL;
        return 0;
    }

    memcpy(destination, &pointer, sizeof(pointer));
    return 1;
}

static int cbg_write_scalar(void* destination, uint64_t descriptor, const CBGGeneric* value) {
    uint64_t raw;
    long double number;
    int is_integer = cbg_read_u64(value, &raw);

    if (is_integer) {
        switch (descriptor) {
            case CBG_TYPE_ID_INT: { int32_t v = (int32_t)(int64_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_SHORT: { int16_t v = (int16_t)(int64_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_LONG: { int64_t v = (int64_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_CHAR: { int8_t v = (int8_t)(int64_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_BYTE: { uint8_t v = (uint8_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_BOOL: { uint8_t v = raw != 0; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_UINT: { uint32_t v = (uint32_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_USHORT: { uint16_t v = (uint16_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_TYPE_ID_ULONG: { uint64_t v = raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_CTYPE_C_LONG: { long v = (long)(int64_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_CTYPE_C_ULONG: { unsigned long v = (unsigned long)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_CTYPE_SIZE: { size_t v = (size_t)raw; memcpy(destination, &v, sizeof(v)); return 1; }
            case CBG_CTYPE_C_CHAR: {
                if (CHAR_MIN < 0) {
                    char v = (char)(int64_t)raw;
                    memcpy(destination, &v, sizeof(v));
                } else {
                    char v = (char)raw;
                    memcpy(destination, &v, sizeof(v));
                }
                return 1;
            }
            default: break;
        }
    }

    if (!cbg_read_number(value, &number)) { errno = EINVAL; return 0; }
    switch (descriptor) {
        case CBG_TYPE_ID_INT: { int32_t v = (int32_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_SHORT: { int16_t v = (int16_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_LONG: { int64_t v = (int64_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_FLOAT: { float v = (float)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_DOUBLE: { double v = (double)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_CHAR: { int8_t v = (int8_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_BYTE: { uint8_t v = (uint8_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_BOOL: { uint8_t v = number != 0; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_UINT: { uint32_t v = (uint32_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_USHORT: { uint16_t v = (uint16_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_TYPE_ID_ULONG: { uint64_t v = (uint64_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_CTYPE_C_LONG: { long v = (long)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_CTYPE_C_ULONG: { unsigned long v = (unsigned long)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_CTYPE_SIZE: { size_t v = (size_t)number; memcpy(destination, &v, sizeof(v)); return 1; }
        case CBG_CTYPE_C_CHAR: { char v = (char)number; memcpy(destination, &v, sizeof(v)); return 1; }
        default: errno = EINVAL; return 0;
    }
}

static int cbg_write_struct(void* destination, const CBGGeneric* value, CBGTypeNode* node) {
    size_t* offsets;
    size_t i;
    (void)value;
    if (!node || !node->source_array) { errno = EINVAL; return 0; }
    offsets = (size_t*)calloc(node->count ? node->count : 1, sizeof(*offsets));
    if (!offsets) { errno = ENOMEM; return 0; }
    if (ffi_get_struct_offsets(FFI_DEFAULT_ABI, &node->ffi, offsets) != FFI_OK) {
        free(offsets); errno = EINVAL; return 0;
    }
    for (i = 0; i < node->count; ++i) {
        uint64_t descriptor;
        void* field_destination = (unsigned char*)destination + offsets[i];
        const CBGGeneric* field_type = cbg_array_at(node->source_array, i * 2);
        const CBGGeneric* field_value = cbg_array_at(node->source_array, i * 2 + 1);
        if (!field_type || !field_value || !cbg_read_u64(field_type, &descriptor)) {
            free(offsets); errno = EINVAL; return 0;
        }
        if (descriptor == CBG_CTYPE_STRUCT) {
            CBGTypeNode* child = node->children[i];
            if (!cbg_write_struct(field_destination, field_value, child)) { free(offsets); return 0; }
        } else if (descriptor == CBG_CTYPE_POINTER) {
            if (!cbg_write_pointer(field_destination, field_value)) { free(offsets); return 0; }
        } else if (!cbg_write_scalar(field_destination, descriptor, field_value)) {
            free(offsets); return 0;
        }
    }
    free(offsets);
    return 1;
}

static int cbg_write_argument(void* destination,
                              uint64_t descriptor,
                              const CBGGeneric* value,
                              CBGTypeNode* node) {
    if (descriptor == CBG_CTYPE_POINTER) return cbg_write_pointer(destination, value);
    if (descriptor == CBG_CTYPE_STRUCT) return cbg_write_struct(destination, value, node);
    return cbg_write_scalar(destination, descriptor, value);
}

#if !defined(_WIN32)

static void* cbg_shared_libc = NULL;

static void cbg_flush_shared_libc(void) {

    typedef int (*cbg_fflush_fn)(void*);
    cbg_fflush_fn flush;
    void* symbol;
    if (!cbg_shared_libc) return;
    symbol = dlsym(cbg_shared_libc, "fflush");
    if (!symbol) return;
    flush = (cbg_fflush_fn)symbol;
    flush(NULL);
}

static void* cbg_open_shared_libc(const char* path) {
    if (!cbg_shared_libc) {
        cbg_shared_libc = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (cbg_shared_libc) atexit(cbg_flush_shared_libc);
    }
    return cbg_shared_libc;
}
#endif

#if defined(_WIN32)

typedef struct CBGWindowsTimespec {
    int64_t seconds;
    int64_t nanos;
} CBGWindowsTimespec;

typedef struct CBGWindowsTm {
    int32_t second, minute, hour;
    int32_t day, month, year;
    int32_t weekday, yearday, isdst;
    int32_t padding;
    int64_t gmtoff;
    const char* zone;
} CBGWindowsTm;

static int* cbg_windows_errno_location(void) {

    return _errno();
}

static void cbg_windows_file_time(FILETIME* out) {
    typedef void (WINAPI* PreciseFn)(LPFILETIME);
    static PreciseFn precise = NULL;
    static int looked = 0;
    if (!looked) {
        HMODULE kernel = GetModuleHandleA("kernel32.dll");
        looked = 1;
        if (kernel) precise = (PreciseFn)(void*)GetProcAddress(kernel, "GetSystemTimePreciseAsFileTime");
    }
    if (precise) { precise(out); return; }
    GetSystemTimeAsFileTime(out);
}

static void cbg_windows_split_ticks(uint64_t ticks, CBGWindowsTimespec* out) {
    out->seconds = (int64_t)(ticks / 10000000ull);
    out->nanos = (int64_t)((ticks % 10000000ull) * 100ull);
}

static int cbg_windows_clock_gettime(int clock_id, CBGWindowsTimespec* out) {
    if (!out) { errno = EINVAL; return -1; }
    switch (clock_id) {
    case 0: {
        FILETIME stamp;
        uint64_t ticks;
        cbg_windows_file_time(&stamp);
        ticks = ((uint64_t)stamp.dwHighDateTime << 32) | (uint64_t)stamp.dwLowDateTime;

        ticks -= 116444736000000000ull;
        cbg_windows_split_ticks(ticks, out);
        return 0;
    }
    case 1: case 4: case 7: {
        LARGE_INTEGER counter, frequency;
        if (!QueryPerformanceCounter(&counter) || !QueryPerformanceFrequency(&frequency) ||
            frequency.QuadPart <= 0) {
            errno = EINVAL;
            return -1;
        }
        out->seconds = counter.QuadPart / frequency.QuadPart;
        out->nanos = (int64_t)((counter.QuadPart % frequency.QuadPart) * 1000000000ll /
                               frequency.QuadPart);
        return 0;
    }
    case 2: case 3: {
        FILETIME created, exited, kernel, user;
        uint64_t ticks;
        BOOL ok = clock_id == 2
            ? GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)
            : GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user);
        if (!ok) { errno = EINVAL; return -1; }
        ticks = (((uint64_t)kernel.dwHighDateTime << 32) | (uint64_t)kernel.dwLowDateTime) +
                (((uint64_t)user.dwHighDateTime << 32) | (uint64_t)user.dwLowDateTime);
        cbg_windows_split_ticks(ticks, out);
        return 0;
    }
    }
    errno = EINVAL;
    return -1;
}

static int cbg_windows_clock_getres(int clock_id, CBGWindowsTimespec* out) {
    if (!out) { errno = EINVAL; return -1; }
    switch (clock_id) {
    case 0:

        out->seconds = 0;
        out->nanos = 100;
        return 0;
    case 1: case 4: case 7: {
        LARGE_INTEGER frequency;
        if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
            errno = EINVAL;
            return -1;
        }
        out->seconds = 0;
        out->nanos = 1000000000ll / frequency.QuadPart;
        return 0;
    }
    case 2: case 3:
        out->seconds = 0;
        out->nanos = 100;
        return 0;
    }
    errno = EINVAL;
    return -1;
}

static int cbg_windows_nanosleep(const CBGWindowsTimespec* request, CBGWindowsTimespec* remaining) {
    int64_t milliseconds;
    if (!request || request->seconds < 0 || request->nanos < 0 || request->nanos >= 1000000000ll) {
        errno = EINVAL;
        return -1;
    }
    milliseconds = request->seconds * 1000 + request->nanos / 1000000;

    if (request->nanos % 1000000) milliseconds += 1;
    while (milliseconds > 0) {
        DWORD slice = milliseconds > 0x7fffffff ? 0x7fffffff : (DWORD)milliseconds;
        Sleep(slice);
        milliseconds -= slice;
    }

    if (remaining) { remaining->seconds = 0; remaining->nanos = 0; }
    return 0;
}

static const char* cbg_windows_zone_name(int64_t offset) {
    static char name[32];
    const char* tz = getenv("TZ");
    size_t start = 0;
    if (tz) {
        while ((tz[start] >= 'A' && tz[start] <= 'Z') || (tz[start] >= 'a' && tz[start] <= 'z')) start++;
        if (start >= 3 && start < sizeof name) {
            memcpy(name, tz, start);
            name[start] = '\0';
            return name;
        }
    }
    if (offset == 0) return "UTC";
    {
        int64_t minutes = offset / 60;
        char sign = minutes < 0 ? '-' : '+';
        if (minutes < 0) minutes = -minutes;
        snprintf(name, sizeof name, "UTC%c%02d:%02d", sign, (int)(minutes / 60), (int)(minutes % 60));
    }
    return name;
}

static struct tm* cbg_windows_localtime_r(const time_t* when, CBGWindowsTm* out) {
    struct tm local;
    time_t moment;
    if (!when || !out) { errno = EINVAL; return NULL; }
    moment = *when;
    if (localtime_s(&local, &moment) != 0) { errno = EINVAL; return NULL; }
    memset(out, 0, sizeof(*out));
    out->second = local.tm_sec;
    out->minute = local.tm_min;
    out->hour = local.tm_hour;
    out->day = local.tm_mday;
    out->month = local.tm_mon;
    out->year = local.tm_year;
    out->weekday = local.tm_wday;
    out->yearday = local.tm_yday;
    out->isdst = local.tm_isdst;

    out->gmtoff = (int64_t)_mkgmtime(&local) - (int64_t)moment;
    out->zone = cbg_windows_zone_name(out->gmtoff);
    return (struct tm*)out;
}

static int cbg_windows_getentropy(void* buffer, size_t length) {

    typedef BOOLEAN (WINAPI* RandomFn)(PVOID, ULONG);
    static RandomFn generator = NULL;
    static int looked = 0;
    if (length > 256) { errno = EIO; return -1; }
    if (!looked) {
        HMODULE module = LoadLibraryA("advapi32.dll");
        looked = 1;
        if (module) generator = (RandomFn)(void*)GetProcAddress(module, "SystemFunction036");
    }
    if (!generator) { errno = EIO; return -1; }
    if (!generator(buffer, (ULONG)length)) { errno = EIO; return -1; }
    return 0;
}

static int cbg_windows_getpid(void) {
    return (int)_getpid();
}

static void* cbg_windows_posix_symbol(const char* name) {
    if (strcmp(name, "__errno_location") == 0) return (void*)cbg_windows_errno_location;
    if (strcmp(name, "clock_gettime") == 0) return (void*)cbg_windows_clock_gettime;
    if (strcmp(name, "clock_getres") == 0) return (void*)cbg_windows_clock_getres;
    if (strcmp(name, "nanosleep") == 0) return (void*)cbg_windows_nanosleep;
    if (strcmp(name, "localtime_r") == 0) return (void*)cbg_windows_localtime_r;
    if (strcmp(name, "getentropy") == 0) return (void*)cbg_windows_getentropy;
    if (strcmp(name, "getpid") == 0) return (void*)cbg_windows_getpid;
    return NULL;
}
#endif

static void* cbg_resolve_symbol(const char* name) {
#if defined(_WIN32)
    {
        void* shim = cbg_windows_posix_symbol(name);
        if (shim) return shim;
    }
    const char* separator = strchr(name, '!');
    if (separator) {
        size_t length = (size_t)(separator - name);
        char* library = (char*)malloc(length + 1);
        HMODULE module;
        FARPROC symbol;
        if (!library) { errno = ENOMEM; return NULL; }
        memcpy(library, name, length); library[length] = '\0';
        module = LoadLibraryA(library);
        free(library);
        if (!module) { errno = ENOENT; return NULL; }
        symbol = GetProcAddress(module, separator + 1);
        if (!symbol) {
            FreeLibrary(module);
            errno = ENOENT;
            return NULL;
        }
        return (void*)symbol;
    }
    {

        static const char* const crts[] = { "ucrtbased.dll", "ucrtbase.dll", "msvcrt.dll", NULL };
        HMODULE module = GetModuleHandleA(NULL);
        FARPROC symbol = module ? GetProcAddress(module, name) : NULL;
        int index;
        if (symbol) return (void*)symbol;
        for (index = 0; crts[index]; index++) {
            HMODULE crt = GetModuleHandleA(crts[index]);
            if (!crt) continue;
            symbol = GetProcAddress(crt, name);
            if (symbol) return (void*)symbol;
        }
        errno = ENOENT;
        return NULL;
    }
#else
    const char* separator = strchr(name, '!');
    if (separator) {
        size_t length = (size_t)(separator - name);
        char* library = (char*)malloc(length + 1);
        void* handle;
        void* symbol;
        if (!library) { errno = ENOMEM; return NULL; }
        memcpy(library, name, length); library[length] = '\0';
        handle = dlopen(library, RTLD_NOW | RTLD_LOCAL);
        free(library);
        if (!handle) { errno = ENOENT; return NULL; }
        symbol = dlsym(handle, separator + 1);
        if (!symbol) {
            dlclose(handle);
            errno = ENOENT;
            return NULL;
        }
        return symbol;
    }

    {
        void* symbol = dlsym(RTLD_DEFAULT, name);
        if (symbol) return symbol;
    }

#if defined(__APPLE__)
    {
        void* libc_handle = cbg_open_shared_libc("/usr/lib/libSystem.B.dylib");
        if (libc_handle) {
            void* symbol = dlsym(libc_handle, name);
            if (symbol) return symbol;
        }
    }
#else
    {
        void* libc_handle = cbg_open_shared_libc("libc.so.6");
        if (libc_handle) {
            void* symbol = dlsym(libc_handle, name);
            if (symbol) return symbol;
        }
    }
#endif
    errno = ENOENT;
    return NULL;
#endif
}

#define CBG_SYMBOL_BUCKETS 256

typedef struct CBGSymbol {
    char* name;
    void* function;
    struct CBGSymbol* next;
} CBGSymbol;

static CBGSymbol* cbg_symbols[CBG_SYMBOL_BUCKETS];

static size_t cbg_symbol_bucket(const char* name) {

    uint32_t hash = 2166136261u;
    const unsigned char* character = (const unsigned char*)name;
    while (*character) {
        hash ^= (uint32_t)*character++;
        hash *= 16777619u;
    }
    return (size_t)hash & (CBG_SYMBOL_BUCKETS - 1);
}

static void* cbg_cached_symbol(const char* name) {
    size_t bucket = cbg_symbol_bucket(name);
    CBGSymbol* entry = cbg_symbols[bucket];
    CBGSymbol* added;
    char* copy;
    void* function;

    while (entry) {
        if (strcmp(entry->name, name) == 0) return entry->function;
        entry = entry->next;
    }

    function = cbg_resolve_symbol(name);
    if (!function) return NULL;

    added = (CBGSymbol*)malloc(sizeof(*added));
    copy = added ? (char*)malloc(strlen(name) + 1) : NULL;
    if (!added || !copy) {
        free(added);
        free(copy);
        return function;
    }
    memcpy(copy, name, strlen(name) + 1);
    added->name = copy;
    added->function = function;
    added->next = cbg_symbols[bucket];
    cbg_symbols[bucket] = added;
    return function;
}

static size_t cbg_round_up(size_t value, size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

static size_t cbg_argument_alignment(ffi_type* type) {
    return type->alignment < sizeof(void*) ? sizeof(void*) : type->alignment;
}

static size_t cbg_argument_size(ffi_type* type) {

    return type->size ? type->size : sizeof(void*);
}

#define CBG_INLINE_ARGUMENTS 8

#define CBG_INLINE_STORAGE 256

long long __cabbagelang_unsafe_syscall_C(const char* function_name, CBGArray* arguments) {

    ffi_cif cif;
    ffi_type* inline_types[CBG_INLINE_ARGUMENTS];
    void* inline_values[CBG_INLINE_ARGUMENTS];
    uint64_t inline_descriptors[CBG_INLINE_ARGUMENTS];
    CBGTypeNode* inline_roots[CBG_INLINE_ARGUMENTS];

    union {
        long double widest;
        unsigned char bytes[CBG_INLINE_STORAGE];
    } inline_storage;
    ffi_type** argument_types = inline_types;
    void** argument_values = inline_values;
    uint64_t* descriptors = inline_descriptors;
    CBGTypeNode** root_nodes = inline_roots;
    void* storage = NULL;
    int on_heap = 0;
    int storage_on_heap = 0;
    CBGTypeList owned = {0};
    void* function;
    uint64_t result = 0;
    int succeeded = 0;
    size_t pairs;
    size_t first;
    size_t fixed_arguments;
    size_t count;
    size_t storage_size;
    size_t offset;
    size_t i;
    int variadic;

    errno = 0;
    if (!function_name || !arguments || arguments->size < 0 ||
        (arguments->size & 1) != 0 || arguments->elem_size < (int32_t)sizeof(CBGGeneric) ||
        (arguments->size && !arguments->data)) {
        errno = EINVAL;
        return -1;
    }

    function = cbg_cached_symbol(function_name);
    if (!function) return -1;

    pairs = (size_t)arguments->size / 2;
    first = 0;
    fixed_arguments = 0;
    variadic = 0;

    if (pairs > 0) {
        uint64_t marker;
        const CBGGeneric* marker_pair = cbg_array_at(arguments, 0);
        if (marker_pair && marker_pair->type_id == CBG_TYPE_ID_LONG &&
            cbg_read_u64(marker_pair, &marker) && marker == CBG_CTYPE_VARARGS) {
            uint64_t declared;
            const CBGGeneric* declared_pair = cbg_array_at(arguments, 1);
            if (!declared_pair || !cbg_read_u64(declared_pair, &declared) || declared > (uint64_t)(pairs - 1)) {
                errno = EINVAL;
                return -1;
            }
            variadic = 1;
            fixed_arguments = (size_t)declared;
            first = 1;
        }
    }

    count = pairs - first;
    if (count > CBG_INLINE_ARGUMENTS) {
        on_heap = 1;
        argument_types = (ffi_type**)calloc(count, sizeof(*argument_types));
        argument_values = (void**)calloc(count, sizeof(*argument_values));
        descriptors = (uint64_t*)calloc(count, sizeof(*descriptors));
        root_nodes = (CBGTypeNode**)calloc(count, sizeof(*root_nodes));
        if (!argument_types || !argument_values || !descriptors || !root_nodes) {
            errno = ENOMEM;
            goto cleanup;
        }
    }

    for (i = 0; i < count; ++i) {
        const CBGGeneric* type_pair = cbg_array_at(arguments, (first + i) * 2);
        const CBGGeneric* value_pair = cbg_array_at(arguments, (first + i) * 2 + 1);
        if (!type_pair || !value_pair || type_pair->type_id != CBG_TYPE_ID_LONG ||
            !cbg_read_u64(type_pair, &descriptors[i])) {
            errno = EINVAL;
            goto cleanup;
        }
        argument_types[i] = cbg_build_ffi_type(descriptors[i], value_pair, &owned, &root_nodes[i]);
        if (!argument_types[i]) goto cleanup;
    }

    if (variadic) {
        if (ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, (unsigned int)fixed_arguments, (unsigned int)count,
                             &ffi_type_uint64, argument_types) != FFI_OK) {
            errno = EINVAL;
            goto cleanup;
        }
    } else if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, (unsigned int)count,
                            &ffi_type_uint64, argument_types) != FFI_OK) {
        errno = EINVAL;
        goto cleanup;
    }

    storage_size = 0;
    for (i = 0; i < count; ++i) {
        storage_size = cbg_round_up(storage_size, cbg_argument_alignment(argument_types[i]))
                       + cbg_argument_size(argument_types[i]);
    }
    if (storage_size) {
        if (storage_size <= CBG_INLINE_STORAGE) {
            storage = inline_storage.bytes;
            memset(storage, 0, storage_size);
        } else {
            storage = calloc(1, storage_size);
            if (!storage) { errno = ENOMEM; goto cleanup; }
            storage_on_heap = 1;
        }
    }

    offset = 0;
    for (i = 0; i < count; ++i) {
        offset = cbg_round_up(offset, cbg_argument_alignment(argument_types[i]));
        argument_values[i] = (char*)storage + offset;
        offset += cbg_argument_size(argument_types[i]);
        if (!cbg_write_argument(argument_values[i], descriptors[i],
                                cbg_array_at(arguments, (first + i) * 2 + 1), root_nodes[i]))
            goto cleanup;
    }

    ffi_call(&cif, FFI_FN(function), &result, argument_values);
    succeeded = 1;

cleanup:
    if (storage_on_heap) free(storage);
    if (on_heap) {
        free(argument_types);
        free(argument_values);
        free(descriptors);
        free(root_nodes);
    }
    cbg_free_type_list(&owned);
    return succeeded ? (long long)result : -1;
}

typedef struct CBGFunction {
    uint64_t total;
    int64_t code;
    int64_t self;
    int64_t result;
    int64_t arity;
    int64_t receiver;
    const uint64_t* parameters;
    const uint64_t* classes;
} CBGFunction;

enum {
    CBG_FUNCTION_OK = 0,
    CBG_FUNCTION_NOT_PACKED = 1,
    CBG_FUNCTION_BAD_ARGUMENTS = 2,
    CBG_FUNCTION_BAD_VALUE = 3,
    CBG_FUNCTION_BAD_CLASS = 4,
    CBG_FUNCTION_BAD_GENERIC = 5,
    CBG_FUNCTION_BAD_RESULT = 6,
    CBG_FUNCTION_NO_MEMORY = 7,
    CBG_FUNCTION_BAD_SIGNATURE = 8,
};

int __cabbagelang_function_error = CBG_FUNCTION_OK;

static void cbg_function_fail(int code) {
    __cabbagelang_function_error = code;
    errno = code == CBG_FUNCTION_NO_MEMORY ? ENOMEM : EINVAL;
}

const char* __cabbagelang_function_error_message(int code) {
    switch (code) {
        case CBG_FUNCTION_NOT_PACKED:
            return "Function.invoke: the object holds no method to call";
        case CBG_FUNCTION_BAD_ARGUMENTS:
            return "Function.invoke: the arguments Array must hold one element per written parameter";
        case CBG_FUNCTION_BAD_VALUE:
            return "Function.invoke: an argument is not a value that can be passed to this method";
        case CBG_FUNCTION_BAD_CLASS:
            return "Function.invoke: an argument is not an instance of the class the parameter declares";
        case CBG_FUNCTION_BAD_GENERIC:
            return "Function.invoke: a Generic parameter needs a Generic argument";
        case CBG_FUNCTION_BAD_RESULT:
            return "Function.invokeInto: the result does not fit the variable it would be written into";
        case CBG_FUNCTION_NO_MEMORY:
            return "Function.invoke: out of memory while building the call";
        case CBG_FUNCTION_BAD_SIGNATURE:
            return "Function.invoke: the parameter list of this method cannot be described";
        default:
            return "Function.invoke: the call was refused";
    }
}

extern const int64_t __cbg_class_parents[][3];
extern const int64_t __cbg_class_parent_count;

static void* cbg_upcast(void* payload, uint64_t instance_type, uint64_t declared,
                        int depth, int* accepted) {
    int64_t link;
    *accepted = 0;
    if (payload == NULL) return NULL;
    if (declared == 0 || instance_type == declared) {
        *accepted = 1;
        return payload;
    }
    if (depth > 16) return NULL;
    for (link = 0; link < __cbg_class_parent_count; ++link) {
        void* parent;
        int deeper;
        if ((uint64_t)__cbg_class_parents[link][0] != instance_type) continue;
        if (__cbg_class_parents[link][2] < 0) {
            parent = payload;
        } else {
            parent = ((void**)payload)[__cbg_class_parents[link][2]];
        }
        if (parent == NULL) continue;
        parent = cbg_upcast(parent, (uint64_t)__cbg_class_parents[link][1], declared, depth + 1, &deeper);
        if (deeper) {
            *accepted = 1;
            return parent;
        }
    }
    return NULL;
}

static ffi_type* cbg_result_ffi_type(uint64_t descriptor) {
    if (descriptor == CBG_TYPE_ID_VOID) return &ffi_type_void;
    if (descriptor == CBG_TYPE_ID_GENERIC) return &ffi_type_pointer;
    return cbg_scalar_ffi_type(descriptor);
}

static size_t cbg_result_size(uint64_t descriptor) {
    switch (descriptor) {
        case CBG_TYPE_ID_VOID: return 0;
        case CBG_TYPE_ID_INT: return sizeof(int32_t);
        case CBG_TYPE_ID_SHORT: return sizeof(int16_t);
        case CBG_TYPE_ID_CHAR: return sizeof(int8_t);
        case CBG_TYPE_ID_BYTE:
        case CBG_TYPE_ID_BOOL: return 1;
        case CBG_TYPE_ID_FLOAT: return sizeof(float);
        case CBG_TYPE_ID_DOUBLE: return sizeof(double);
        case CBG_TYPE_ID_LONG: return sizeof(int64_t);
        case CBG_CTYPE_POINTER:
        case CBG_TYPE_ID_GENERIC: return sizeof(void*);
        default: return 0;
    }
}

static long long cbg_result_answer(uint64_t descriptor, uint64_t raw) {
    switch (descriptor) {
        case CBG_TYPE_ID_VOID: return 0;
        case CBG_TYPE_ID_INT: return (long long)(int32_t)(uint32_t)raw;
        case CBG_TYPE_ID_SHORT: return (long long)(int16_t)(uint16_t)raw;
        case CBG_TYPE_ID_CHAR: return (long long)(int8_t)(uint8_t)raw;
        case CBG_TYPE_ID_BYTE: return (long long)(uint8_t)raw;
        case CBG_TYPE_ID_BOOL: return (long long)(uint8_t)raw;
        case CBG_TYPE_ID_UINT: return (long long)(uint32_t)raw;
        case CBG_TYPE_ID_USHORT: return (long long)(uint16_t)raw;
        default: return (long long)raw;
    }
}

static int cbg_write_instance(void* destination, const CBGGeneric* value, uint64_t declared) {
    void* pointer = NULL;
    if (value && value->type_id != 0) {
        int accepted = 0;
        void* payload = cbg_generic_data(value);
        pointer = cbg_upcast(payload, (uint64_t)value->type_id, declared, 0, &accepted);
        if (!accepted || !pointer) {
            cbg_function_fail(payload ? CBG_FUNCTION_BAD_CLASS : CBG_FUNCTION_BAD_VALUE);
            return 0;
        }
    }
    memcpy(destination, &pointer, sizeof(pointer));
    return 1;
}

static int cbg_write_generic(void* destination, const CBGGeneric* value) {
    void* pointer;
    if (!value || value->type_id != CBG_TYPE_ID_GENERIC) { cbg_function_fail(CBG_FUNCTION_BAD_GENERIC); return 0; }
    pointer = cbg_generic_data(value);
    if (!pointer) { cbg_function_fail(CBG_FUNCTION_BAD_GENERIC); return 0; }
    memcpy(destination, &pointer, sizeof(pointer));
    return 1;
}

#define CBG_INVOKE_ARGUMENTS 16
#define CBG_INVOKE_STORAGE 384

typedef struct CBGInvokeFrame {
    ffi_type* types[CBG_INVOKE_ARGUMENTS];
    void* values[CBG_INVOKE_ARGUMENTS];
    union {
        long double widest;
        unsigned char bytes[CBG_INVOKE_STORAGE];
    } storage;
} CBGInvokeFrame;

long long __cabbagelang_function_invoke(void* function_object, CBGArray* arguments, void* result_reference) {
    const CBGFunction* function = (const CBGFunction*)function_object;
    ffi_cif cif;
    CBGInvokeFrame frame;
    ffi_type** argument_types;
    void** argument_values;
    void* storage = NULL;
    int on_heap = 0;
    int storage_on_heap = 0;
    uint64_t result_descriptor;
    ffi_type* result_type;

    union {
        long double widest;
        uint64_t integer;
        double real;
        void* pointer;
    } result;
    size_t count;
    size_t first;
    size_t storage_size;
    size_t offset;
    size_t i;
    long long answer = -1;

    errno = 0;
    __cabbagelang_function_error = CBG_FUNCTION_OK;
    memset(&result, 0, sizeof(result));
    if (!function || function->code == 0 || function->arity < 0 ||
        (function->arity > 0 && (!function->parameters || !function->classes))) {
        cbg_function_fail(CBG_FUNCTION_NOT_PACKED);
        return -1;
    }
    if (!arguments || arguments->size < 0 || (size_t)arguments->size != (size_t)function->arity ||
        arguments->elem_size < (int32_t)sizeof(CBGGeneric) ||
        (arguments->size && !arguments->data)) {
        cbg_function_fail(CBG_FUNCTION_BAD_ARGUMENTS);
        return -1;
    }

    result_descriptor = (uint64_t)function->result;
    result_type = cbg_result_ffi_type(result_descriptor);
    if (!result_type) { cbg_function_fail(CBG_FUNCTION_BAD_SIGNATURE); return -1; }

    if (result_reference) {
        const CBGRefer* reference = (const CBGRefer*)result_reference;
        size_t size = cbg_result_size(result_descriptor);
        if (reference->value_type != 0 && reference->slot && size &&
            reference->slot_size != 0 && (size_t)reference->slot_size != size) {
            cbg_function_fail(CBG_FUNCTION_BAD_RESULT);
            return -1;
        }
    }

    first = function->receiver ? 1 : 0;
    count = (size_t)function->arity + first;
    if (count <= CBG_INVOKE_ARGUMENTS) {
        argument_types = frame.types;
        argument_values = frame.values;
    } else {
        argument_types = (ffi_type**)calloc(count, sizeof(*argument_types));
        argument_values = (void**)calloc(count, sizeof(*argument_values));
        if (!argument_types || !argument_values) { cbg_function_fail(CBG_FUNCTION_NO_MEMORY); goto done; }
        on_heap = 1;
    }
    if (first) argument_types[0] = &ffi_type_pointer;
    for (i = 0; i < (size_t)function->arity; ++i) {
        uint64_t descriptor = function->parameters[i];
        ffi_type* type = (descriptor == CBG_CTYPE_POINTER || descriptor == CBG_TYPE_ID_GENERIC)
                             ? &ffi_type_pointer
                             : cbg_scalar_ffi_type(descriptor);
        if (!type) { cbg_function_fail(CBG_FUNCTION_BAD_SIGNATURE); goto done; }
        argument_types[first + i] = type;
    }

    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, (unsigned int)count, result_type, argument_types) != FFI_OK) {
        cbg_function_fail(CBG_FUNCTION_BAD_SIGNATURE);
        goto done;
    }

    storage_size = 0;
    for (i = 0; i < count; ++i)
        storage_size = cbg_round_up(storage_size, cbg_argument_alignment(argument_types[i]))
                       + cbg_argument_size(argument_types[i]);
    if (storage_size) {
        if (storage_size <= CBG_INVOKE_STORAGE) {
            storage = frame.storage.bytes;
            memset(storage, 0, storage_size);
        } else {
            storage = calloc(1, storage_size);
            if (!storage) { cbg_function_fail(CBG_FUNCTION_NO_MEMORY); goto done; }
            storage_on_heap = 1;
        }
    }

    offset = 0;
    for (i = 0; i < count; ++i) {
        offset = cbg_round_up(offset, cbg_argument_alignment(argument_types[i]));
        argument_values[i] = (char*)storage + offset;
        offset += cbg_argument_size(argument_types[i]);
    }
    if (first) {
        void* receiver = (void*)(uintptr_t)function->self;
        memcpy(argument_values[0], &receiver, sizeof(receiver));
    }
    for (i = 0; i < (size_t)function->arity; ++i) {
        const CBGGeneric* value = cbg_array_at(arguments, i);
        uint64_t descriptor = function->parameters[i];
        if (!value) { cbg_function_fail(CBG_FUNCTION_BAD_ARGUMENTS); goto done; }
        if (descriptor == CBG_CTYPE_POINTER) {
            if (!cbg_write_instance(argument_values[first + i], value, function->classes[i])) goto done;
        } else if (descriptor == CBG_TYPE_ID_GENERIC) {
            if (!cbg_write_generic(argument_values[first + i], value)) goto done;
        } else if (!cbg_write_scalar(argument_values[first + i], descriptor, value)) {
            cbg_function_fail(CBG_FUNCTION_BAD_VALUE);
            goto done;
        }
    }

    ffi_call(&cif, FFI_FN((void*)(uintptr_t)function->code), &result, argument_values);

    __cabbagelang_function_error = CBG_FUNCTION_OK;

    if (result_reference) {
        CBGRefer* reference = (CBGRefer*)result_reference;
        size_t size = cbg_result_size(result_descriptor);
        if (reference->value_type != 0 && reference->slot && size)
            memcpy(reference->slot, &result, size);
    }
    answer = cbg_result_answer(result_descriptor, result.integer);

done:
    if (storage_on_heap) free(storage);
    if (on_heap) {
        free(argument_types);
        free(argument_values);
    }
    return answer;
}
