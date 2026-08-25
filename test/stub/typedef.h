#ifndef STUB_TYPEDEF_H
#define STUB_TYPEDEF_H

/* ================= 替身 typedef.h =================
 * 真 typedef.h 在 include_lib/system/generic/ 下，
 * 里面 include 了 asm/cpu.h、system/malloc.h 等芯片头文件，PC 上编译不过。
 * 而我们代码里其实只用到了 u8/u16/u32 这几个类型，
 * 所以这里定义一份"够用就行"的替身。 */

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef signed char    s8;
typedef signed short   s16;
typedef signed int     s32;

#endif
