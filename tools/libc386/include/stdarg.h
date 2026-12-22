#ifndef _STDARG_H
#define _STDARG_H

#if defined(__GNUC__) || defined(__clang__)
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)
#define va_copy(dst, src)  __builtin_va_copy(dst, src)
#else
/* Generic i386 cdecl fallback (4-byte aligned stack slots) */
typedef char *va_list;
#define __va_slot(t)       ((sizeof(t) + 3u) & ~3u)
#define va_start(ap, last) ((ap) = (char *)&(last) + __va_slot(last))
#define va_arg(ap, type)   (*(type *)(((ap) += __va_slot(type)) - __va_slot(type)))
#define va_end(ap)         ((void)(ap))
#define va_copy(dst, src)  ((void)((dst) = (src)))
#endif

#endif /* _STDARG_H */
