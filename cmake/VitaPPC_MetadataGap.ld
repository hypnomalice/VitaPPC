/* Group hot code (.text.hot) contiguously ahead of cold code (.text.unlikely)
 * for Cortex-A9 32 KiB L1I & 512-entry BTB locality. */
SECTIONS
{
    .text.hot : ALIGN(32)
    {
        *(.text.hot .text.hot.*)
    }
}
INSERT BEFORE .text;

/* vita-elf-create appends SCE metadata to segment 0 (.text / .eh_frame).
 * Reserve a 16 KiB gap before writable data so large recompiled binaries
 * never collide with the 64 KiB segment alignment boundary. */
SECTIONS
{
    . = ALIGN(0x1000);
    . += 0x4000;
}
INSERT AFTER .eh_frame;
