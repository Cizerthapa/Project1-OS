#include "project6.h"

#if PROJECT == 6
int kernel()
{
    startkernel(startshell);
    return 0;
}
#endif

// Delete the file that is currently opened
int deleteFile()
{
    if (!currentFile.isOpened)
    {
        print("Err  no file open");
        return 1;
    }

    // Free all FAT clusters belonging to this file
    uint16 cluster = currentFile.directoryEntry->startingCluster;
    while (cluster != 0xFFFF)
    {
        uint16 next = fat0->clusters[cluster];
        fat0->clusters[cluster] = 0x0000;
        fat1->clusters[cluster] = 0x0000;
        cluster = next;
    }

    if (writeFATs())
    {
        print("Err  writeFATs failed");
        return 1;
    }

    // Find the last directory entry so we can copy it over the deleted one
    directory_entry_t *deleted = currentFile.directoryEntry;
    directory_entry_t *entry = (directory_entry_t *)currentDirectory.startingAddress;

    while (entry->filename[0] != 0)
        entry++;

    // step back to the actual last entry
    entry--;

    // Copy the last entry into the deleted slot, then clear the last slot
    if (entry != deleted)
    {
        stringcopy((char *)entry->filename, (char *)deleted->filename, 8);
        stringcopy((char *)entry->ext,      (char *)deleted->ext,      3);
        deleted->attributes      = entry->attributes;
        deleted->startingCluster = entry->startingCluster;
        deleted->fileSize        = entry->fileSize;
    }

    entry->filename[0] = 0x00;

    if (writeCurrentDirectory())
    {
        print("Err  writeCurrentDirectory failed");
        return 1;
    }

    currentFile.isOpened = 0;
    return 0;
}

// Delete an empty subdirectory inside the current directory
int deleteSubdirectory(char *directoryName)
{
    if (!currentDirectory.isOpened)
    {
        print("Err  no directory open");
        return 1;
    }

    // Find the subdirectory entry by name and attribute 0x10
    directory_entry_t *entry = (directory_entry_t *)currentDirectory.startingAddress;
    char found = 0;

    while (entry->filename[0] != 0)
    {
        if (stringcompare((char *)entry->filename, directoryName, 8) &&
            (entry->attributes & 0x10))
        {
            found = 1;
            break;
        }
        entry++;
    }

    if (!found)
    {
        print("Err  directory not found");
        return 1;
    }

    // Read the first cluster of the subdirectory to check if it is empty
    uint8 buffer[512];
    uint32 sector = entry->startingCluster + CLUSTER_TO_SECTOR;
    if (floppy_read(0, sector, (void *)buffer, 512))
    {
        print("Err  floppy_read failed");
        return 1;
    }

    // The third entry (index 2) must be empty; the first two are "." and ".."
    directory_entry_t *third = (directory_entry_t *)buffer + 2;
    if (third->filename[0] != 0)
    {
        print("Err  directory not empty");
        return 1;
    }

    // Free all FAT clusters belonging to this subdirectory
    uint16 cluster = entry->startingCluster;
    while (cluster != 0xFFFF)
    {
        uint16 next = fat0->clusters[cluster];
        fat0->clusters[cluster] = 0x0000;
        fat1->clusters[cluster] = 0x0000;
        cluster = next;
    }

    if (writeFATs())
    {
        print("Err  writeFATs failed");
        return 1;
    }

    // Replace the deleted entry with the last entry, then clear the last slot
    directory_entry_t *deleted = entry;
    entry = (directory_entry_t *)currentDirectory.startingAddress;

    while (entry->filename[0] != 0)
        entry++;

    entry--;

    if (entry != deleted)
    {
        stringcopy((char *)entry->filename, (char *)deleted->filename, 8);
        stringcopy((char *)entry->ext,      (char *)deleted->ext,      3);
        deleted->attributes      = entry->attributes;
        deleted->startingCluster = entry->startingCluster;
        deleted->fileSize        = entry->fileSize;
    }

    entry->filename[0] = 0x00;

    if (writeCurrentDirectory())
    {
        print("Err  writeCurrentDirectory failed");
        return 1;
    }

    return 0;
}
