/* Saltos de las exportaciones de version.dll a la DLL real (tabla g_version_real, rellenada en DllMain). */
    .intel_syntax noprefix
    .text
    .macro STUB n
    .globl proxy_\n
proxy_\n:
    jmp qword ptr [rip + g_version_real + 8*\n]
    .endm
    STUB 0
    STUB 1
    STUB 2
    STUB 3
    STUB 4
    STUB 5
    STUB 6
    STUB 7
    STUB 8
    STUB 9
    STUB 10
    STUB 11
    STUB 12
    STUB 13
    STUB 14
    STUB 15
    STUB 16
