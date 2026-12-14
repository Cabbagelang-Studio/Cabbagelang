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

#ifndef CABBAGELANG_UNSAFE_ABI_H
#define CABBAGELANG_UNSAFE_ABI_H

#include <stdint.h>

#define CBG_TYPE_ID_INT       1ULL
#define CBG_TYPE_ID_SHORT     2ULL
#define CBG_TYPE_ID_LONG      3ULL
#define CBG_TYPE_ID_FLOAT     4ULL
#define CBG_TYPE_ID_DOUBLE    5ULL
#define CBG_TYPE_ID_CHAR      6ULL
#define CBG_TYPE_ID_BYTE      7ULL
#define CBG_TYPE_ID_BOOL      8ULL
#define CBG_TYPE_ID_VOID      9ULL
#define CBG_TYPE_ID_UINT      10ULL
#define CBG_TYPE_ID_USHORT    11ULL
#define CBG_TYPE_ID_ULONG     12ULL

#define CBG_TYPE_ID_STRING    256ULL
#define CBG_TYPE_ID_ARRAY     257ULL
#define CBG_TYPE_ID_REFER     258ULL
#define CBG_TYPE_ID_GENERIC   259ULL

#define CBG_CTYPE_POINTER     0x4342470000000001ULL
#define CBG_CTYPE_STRUCT      0x4342470000000002ULL
#define CBG_CTYPE_C_LONG      0x4342470000000003ULL
#define CBG_CTYPE_C_ULONG     0x4342470000000004ULL
#define CBG_CTYPE_SIZE        0x4342470000000005ULL
#define CBG_CTYPE_C_CHAR      0x4342470000000006ULL

#define CBG_CTYPE_VARARGS     0x4342470000000007ULL

#ifdef __cplusplus
inline uint64_t cbg_class_type_id(const char* name) {
    uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name); *p; ++p) {
        hash ^= static_cast<uint64_t>(*p);
        hash *= 1099511628211ULL;
    }
    return (hash & 0x7fffffffffffffffULL) | 0x8000000000000000ULL;
}
#endif

#endif
