/* Mac and Linux: puts library.zip into the binary. On Windows it is a resource, see CMakeLists.txt. */
#ifdef __APPLE__
 #define NAME(x) "_" #x
 #define SECTION ".section __TEXT,__const\n"
 #define LOCAL ".private_extern "
 #define AFTER ".text\n"
#else
 #define NAME(x) #x
 #define SECTION ".section .rodata\n"
 #define LOCAL ".hidden "
 #define AFTER ".text\n"
#endif
__asm__ (SECTION
         ".globl " NAME (plugxoloti_library_zip) "\n" LOCAL NAME (plugxoloti_library_zip) "\n"
         ".globl " NAME (plugxoloti_library_zip_end) "\n" LOCAL NAME (plugxoloti_library_zip_end) "\n"
         ".p2align 4\n" NAME (plugxoloti_library_zip) ":\n.incbin \"" LIBRARY_ZIP "\"\n" NAME (plugxoloti_library_zip_end) ":\n.byte 0\n" AFTER);
