/* Retain GCC .gcov_info training records when linking with -Wl,--gc-sections
 * without disturbing the VitaPPC_MetadataGap.ld SCE padding.
 * EXTERN pulls weak libgcov serializer symbols out of libgcov.a when prebuilt
 * libVitaPPC.a is linked into a -fprofile-generate consumer binary. */
EXTERN(__gcov_info_to_gcda __gcov_filename_to_gcfn)

SECTIONS
{
    .gcov_info : ALIGN(4)
    {
        __gcov_info_start = .;
        KEEP(*(.gcov_info))
        __gcov_info_end = .;
    }
}
INSERT AFTER .rodata;
