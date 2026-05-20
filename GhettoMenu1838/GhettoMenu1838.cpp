// GhettoMenu1838.cpp : Defines the entry point for the application.
//

#include <xtl.h>
#include <stdio.h>

#include "../Common/AtgConsole.h"
#include "../Common/AtgInput.h"
#include "../Common/AtgUtil.h"

#include "kernel_funcs.h"
#include "hv_funcs.h"

ATG::GAMEPAD*	m_pGamepad; // Gamepad for input
ATG::Console g_console;// console for output

#define CONSOLE_COLOR_BLUE  0xFF4E44D8
#define CONSOLE_COLOR_WHITE 0xFFFFFFFF

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

#define ITEMS_PER_PAGE  7
#define NUM_DRIVE_PATHS 6

static char* drivePathList[NUM_DRIVE_PATHS] = {
    "\\Device\\Mass0\\",
    "\\Device\\Mass1\\",
    "\\Device\\Mass2\\",
    "\\Device\\Harddisk0\\Partition1\\",
    "\\Device\\Cdrom0\\",
	"\\Device\\Flash\\"
};

// ---------------------------------------------------------------------------
// Constants for XeLL
// ---------------------------------------------------------------------------
#define XELL_DEST 0x800000001c000000
#define XELL_BINARY_LEN 0x40000
BYTE xelldata[XELL_BINARY_LEN];

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

struct FileEntry
{
    char name[MAX_PATH];
    bool isDirectory;
};

static FileEntry   g_entries[1024];
static int         g_entryCount     = 0;
static int         g_selectedIndex  = 0;
static int         g_scrollOffset   = 0;

static char        g_currentPath[MAX_PATH] = "mnt:";
static bool        g_atRoot         = true;

static int         g_driveIndex     = 0;
static bool        g_mounted        = false;

// ---------------------------------------------------------------------------
// Drive mounting
// ---------------------------------------------------------------------------
static bool TryMount(int driveIndex)
{
    if (driveIndex < 0 || driveIndex >= NUM_DRIVE_PATHS)
        return false;

    HRESULT hr = MountDrive("mnt:", drivePathList[driveIndex]);
    g_mounted = SUCCEEDED(hr);
    return g_mounted;
}


// ---------------------------------------------------------------------------
// Directory enumeration
// ---------------------------------------------------------------------------

static void EnumerateDirectory(const char* path)
{
    g_entryCount    = 0;
    g_selectedIndex = 0;
    g_scrollOffset  = 0;

    if (!g_mounted)
        return;

    char searchPath[MAX_PATH];
    sprintf(searchPath, "%s\\*", path);

    WIN32_FIND_DATA findData;
    HANDLE hFind = FindFirstFile(searchPath, &findData);

    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        const char* name = findData.cFileName;

        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
            continue;

        if (g_entryCount >= 1024)
            break;

        FileEntry& entry = g_entries[g_entryCount];
        strncpy(entry.name, name, MAX_PATH - 1);
        entry.name[MAX_PATH - 1] = '\0';

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            entry.isDirectory = true;
            g_entryCount++;
        }
        else
        {
            const char* ext = strrchr(name, '.');
            if (ext && (_stricmp(ext, ".xex") == 0 || _stricmp(ext, ".exe") == 0))
            {
                entry.isDirectory = false;
                g_entryCount++;
            }
        }

    } while (FindNextFile(hFind, &findData));

    FindClose(hFind);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

static void Render()
{
    g_console.Clear();

    // Header
    g_console.Format(" 1838 File Launcher\n");
    g_console.Format(" Device: %s \n", drivePathList[g_driveIndex]);
    g_console.Format(" Path:  %s\n", g_currentPath);
    g_console.Format("----------------------------------------\n");

    if (!g_mounted)
    {
        g_console.Format("\n  (device not mounted)\n");
		g_console.Format("----------------------------------------\n");
    }
    else if (g_entryCount == 0)
    {
        g_console.Format("\n  (empty directory)\n");
		g_console.Format("----------------------------------------\n");
    }
    else
    {
        int pageEnd = g_scrollOffset + ITEMS_PER_PAGE;
        if (pageEnd > g_entryCount)
            pageEnd = g_entryCount;

        for (int i = g_scrollOffset; i < pageEnd; i++)
        {
            const FileEntry& e = g_entries[i];
            const char* cursor = (i == g_selectedIndex) ? ">" : " ";
            const char* tag    = e.isDirectory ? "[DIR] " : "[FILE]";
            g_console.Format(" %s %s %s\n", cursor, tag, e.name);
        }

        g_console.Format("----------------------------------------\n");
        g_console.Format(" %d/%d items  (page %d/%d)\n",
            g_selectedIndex + 1,
            g_entryCount,
            (g_selectedIndex / ITEMS_PER_PAGE) + 1,
            (g_entryCount + ITEMS_PER_PAGE - 1) / ITEMS_PER_PAGE);
    }

    g_console.Format(" A=Open  B=Back  Y=Next Device X=Launch XeLL\n");
}

// ---------------------------------------------------------------------------
// Navigation helpers
// ---------------------------------------------------------------------------

static void NavigateInto()
{
    if (g_entryCount == 0)
        return;

    FileEntry& e = g_entries[g_selectedIndex];

    if (e.isDirectory)
    {
        // Build new path
        char newPath[MAX_PATH];
        sprintf(newPath, "%s\\%s", g_currentPath, e.name);
        strncpy(g_currentPath, newPath, MAX_PATH - 1);
        g_atRoot = false;
        EnumerateDirectory(g_currentPath);
    }
    else
    {
        // Launch the file
        char launchPath[MAX_PATH];
        sprintf(launchPath, "%s\\%s", g_currentPath, e.name);
        XLaunchNewImage(launchPath, 0);
        // If we get here the launch failed -- just stay put
    }
}

static void NavigateUp()
{
    if (g_atRoot)
    {
        // B at root -> return to dashboard
        XLaunchNewImage(NULL, 0);
        return;
    }

    // Strip the last path component
    char* lastSlash = strrchr(g_currentPath, '\\');
    if (lastSlash)
    {
        *lastSlash = '\0';
    }

    // Detect whether we've returned to the root "mnt:"
    if (_stricmp(g_currentPath, "mnt:") == 0)
        g_atRoot = true;

    EnumerateDirectory(g_currentPath);
}

static void CycleDrive()
{
    g_driveIndex = (g_driveIndex + 1) % NUM_DRIVE_PATHS;
    TryMount(g_driveIndex);

    // Reset to root of newly mounted drive
    strncpy(g_currentPath, "mnt:", MAX_PATH - 1);
    g_atRoot = true;
    EnumerateDirectory(g_currentPath);
}

void LaunchXell()
{
	// If we're running 1838 with Syscall 0, this is a J-Runner image that has xell-gggggg.bin in flash
	// we can make a few assumptions about the existence and validity of the file
	MountDrive("flash:","\\Device\\Flash\\");

	readFile("flash:\\xell-gggggg.bin", xelldata, XELL_BINARY_LEN);


	HvxExecute(XELL_DEST, (void *)xelldata, XELL_BINARY_LEN);
}


//-------------------------------------------------------------------------------------
// Name: main()
// Desc: The application's entry point
//-------------------------------------------------------------------------------------
void __cdecl main()
{
	g_console.Create("embed:\\font", CONSOLE_COLOR_BLUE, CONSOLE_COLOR_WHITE);

    // Attempt to mount the first drive on startup
    TryMount(g_driveIndex);
    strncpy(g_currentPath, "mnt:", MAX_PATH - 1);
    EnumerateDirectory(g_currentPath);

    DWORD dwPrevButtons = 0;

	// Do an initial render
	Render();

    while (true)
    {
        DWORD dwButtons = ATG::Input::GetMergedInput()->wPressedButtons;

        // Edge-detect: only act on newly pressed buttons this frame
        DWORD dwPressed = dwButtons & ~dwPrevButtons;
        dwPrevButtons   = dwButtons;

        bool needsRedraw = (dwPressed != 0);

        if (dwPressed & XINPUT_GAMEPAD_DPAD_UP)
        {
            if (g_selectedIndex > 0)
            {
                g_selectedIndex--;
                if (g_selectedIndex < g_scrollOffset)
                    g_scrollOffset = g_selectedIndex;
            }
        }

        if (dwPressed & XINPUT_GAMEPAD_DPAD_DOWN)
        {
            if (g_selectedIndex < g_entryCount - 1)
            {
                g_selectedIndex++;
                if (g_selectedIndex >= g_scrollOffset + ITEMS_PER_PAGE)
                    g_scrollOffset = g_selectedIndex - ITEMS_PER_PAGE + 1;
            }
        }

        if (dwPressed & XINPUT_GAMEPAD_A)
            NavigateInto();

        if (dwPressed & XINPUT_GAMEPAD_B)
            NavigateUp();

        if (dwPressed & XINPUT_GAMEPAD_Y)
            CycleDrive();

		if (dwPressed & XINPUT_GAMEPAD_X)
            LaunchXell();

        if (needsRedraw)
            Render();

        // Yield to other threads / avoid hammering the CPU
        Sleep(16);
    }
}

