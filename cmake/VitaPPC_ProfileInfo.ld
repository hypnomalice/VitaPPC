/* Retain GCC .gcov_info training records when linking with -Wl,--gc-sections
 * without disturbing the VitaPPC_MetadataGap.ld SCE padding. */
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
