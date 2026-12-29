/* vita-elf-create appends SCE metadata to segment 0 (.text / .eh_frame).
 * Reserve a 16 KiB gap before writable data so large recompiled binaries
 * never collide with the 64 KiB segment alignment boundary. */
SECTIONS
{
    . = ALIGN(0x1000);
    . += 0x4000;
}
INSERT AFTER .eh_frame;
