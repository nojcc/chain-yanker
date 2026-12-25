// Two memory cards of 8 MB. Each is a folder on the host with plain files, so that saves can be copied and backed up.
// Names, limits and results are the console's. Call these on one thread at a time.
#ifndef PS2HOST_MEMORY_CARD_H
#define PS2HOST_MEMORY_CARD_H

namespace Ps2Host {

const int kMemoryCards = 2;

// What the functions return instead of their result when they fail: the numbers that the console's library gives.
enum MemoryCardError {
    kMemoryCardChanged = -1, // what the first use of a card returns, whatever it is, without doing anything else
    kMemoryCardNotFormatted = -2,
    kMemoryCardFull = -3,
    kMemoryCardNoEntry = -4,  // nothing has this name, or what should be new exists, or the name isn't allowed
    kMemoryCardDenied = -5,   // the card or the host doesn't allow it. If it's the host, the reason is logged
    kMemoryCardNotEmpty = -6, // a folder to delete has something in it, or a file was named instead of a folder
    kMemoryCardTooManyFiles = -7,
    kNoMemoryCard = -12,
};

// Sets the folder that the cards are in, as its folders "1" and "2". They're made when something is first written.
// Until this is called, there are no cards.
void SetMemoryCardFolder(const char* folder);

// Returns 0 if a card can be used, or an error. The first card is 0.
int CheckMemoryCard(int card);

// Returns how much space is left, in KB. An empty card has 8000. As on the console, a file takes whole ones, and so do
// the entries of a folder, with two in each.
int GetMemoryCardSpace(int card);

// Names are paths such as "/folder/file". Without the first slash, they start at the card's current folder. A part has
// up to 31 bytes, without control characters, '*' and '?'. On the host, what some system doesn't allow in a name is
// written as '%' and two digits. Files that a host adds itself, with a dot in front, aren't on the card. Names that
// differ only in upper and lower case are the same on a host where that's so.

const int kMemoryCardRead = 1;
const int kMemoryCardWrite = 2;
const int kMemoryCardCreate = 0x200;

// Opens a file and returns its number. The mode is a sum of the constants above: kMemoryCardCreate makes an empty file,
// whether there was one or not. Up to three can be open.
//
// What's written to a file is kept in memory. Closing it saves everything at once, so that whatever goes wrong before,
// the host has either the old contents or the new ones.
int OpenMemoryCardFile(int card, const char* name, int mode);
int CloseMemoryCardFile(int file);

// Moves to a place in a file, counted from its start (0), from where it is now (1) or from its end (2), and returns it.
int SeekMemoryCardFile(int file, int offset, int origin);

// These return how many bytes they read or wrote. A file that a write doesn't fit in is closed, and not saved.
int ReadMemoryCardFile(int file, void* data, int size);
int WriteMemoryCardFile(int file, const void* data, int size);

// Makes a folder. The console allows that only in the card's outermost one.
int MakeMemoryCardFolder(int card, const char* name);

// Changes the current folder, and stores its path if it's given a place for that.
const int kMemoryCardPathSize = 1024;
int ChangeMemoryCardFolder(int card, const char* name, char* path);

// Deletes a file that isn't open, or an empty folder.
int DeleteFromMemoryCard(int card, const char* name);

// Renames a file or a folder. The new name is only its last part, and can't be one that's there. A file can be open.
int RenameOnMemoryCard(int card, const char* name, const char* newName);

// The time in Japan, as the console keeps it.
struct MemoryCardTime {
    unsigned char reserved;
    unsigned char second;
    unsigned char minute;
    unsigned char hour;
    unsigned char day;
    unsigned char month;
    unsigned short year;
};

// A file or a folder, in the form that the console's library describes one.
struct MemoryCardEntry {
    MemoryCardTime created;
    MemoryCardTime modified;
    unsigned int size; // 0 for a folder
    unsigned short attributes;
    unsigned short reserved;
    unsigned int reserved2;
    unsigned int pocketApplication;
    char name[32];
};

const int kMemoryCardFileAttributes = 0x8497;
const int kMemoryCardFolderAttributes = 0x8427;

// Describes what's in a folder, in the order of the names. The last part of the name is a pattern, in which '*' stands
// for any characters and '?' for one. Skips the first matches, describes up to a count of them, and returns how many it
// described. With a negative count it only counts them. Folders other than the outermost one have "." and ".." too.
int ListMemoryCard(int card, const char* pattern, int first, MemoryCardEntry* entries, int count);

// Returns how many more entries a folder can have before it takes more space, which is 0 or 1.
int CountFreeMemoryCardEntries(int card, const char* folder);

// Both delete everything on a card. After the second, it can't be used until it's formatted or the program starts
// again.
int FormatMemoryCard(int card);
int UnformatMemoryCard(int card);

} // namespace Ps2Host

#endif
