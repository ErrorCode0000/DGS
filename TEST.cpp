#include <windows.h>
#include <vector>
#include <iostream>
#include <algorithm> // Required for removing closed windows
#include <cmath>

// === SETTINGS ===
const float GRAVITY = 0.5f;
const float BOUNCE_FACTOR = 0.6f; // How bouncy the windows are (0.0 to 1.0)
const float FRICTION = 0.98f;     // Air resistance
const int UPDATE_INTERVAL = 30;   // Check for new windows every 30 frames (~0.5 seconds)

struct WindowObj {
    HWND hwnd;
    float x, y;
    float vx, vy;     // Velocity X and Y
    int width, height;
    bool isBeingHeld; // Is the user currently holding this window?
};

std::vector<WindowObj> windows;
RECT workArea; // Area of the screen excluding the taskbar

// Helper: Check if a window is already in our list
bool IsWindowInList(HWND hwnd) {
    for (const auto& win : windows) {
        if (win.hwnd == hwnd) return true;
    }
    return false;
}

// Callback to find visible windows
BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    if (IsWindowInList(hwnd)) return TRUE; // Skip if already added

    if (IsWindowVisible(hwnd) && !IsIconic(hwnd)) {
        char title[256];
        char className[256];
        GetWindowTextA(hwnd, title, sizeof(title));
        GetClassNameA(hwnd, className, sizeof(className));

        // Filter out system windows, taskbar, desktop, and empty titles
        if (strlen(title) > 0 && 
            strcmp(className, "Shell_TrayWnd") != 0 && // Taskbar
            strcmp(className, "Progman") != 0 &&       // Desktop
            strcmp(className, "WorkerW") != 0) {       // Wallpaper container
            
            RECT rect;
            GetWindowRect(hwnd, &rect);
            
            WindowObj obj;
            obj.hwnd = hwnd;
            obj.x = (float)rect.left;
            obj.y = (float)rect.top;
            obj.width = rect.right - rect.left;
            obj.height = rect.bottom - rect.top;
            obj.vx = 0.0f;
            obj.vy = 0.0f;
            obj.isBeingHeld = false;

            // Don't add our own console window (so you can close the app easily)
            if (hwnd != GetConsoleWindow()) {
                 windows.push_back(obj);
                 std::cout << "[+] Captured: " << title << std::endl;
            }
        }
    }
    return TRUE;
}

int main() {
    SetConsoleTitleA("DESKTOP GRAVITY - EN");
    system("color 0B"); // Aqua text
    
    std::cout << "==========================================" << std::endl;
    std::cout << "   DESKTOP GRAVITY SIMULATION " << std::endl;
    std::cout << "==========================================" << std::endl;
    std::cout << " * Gravity is ON." << std::endl;
    std::cout << " * Floor is the Taskbar." << std::endl;
    std::cout << " * Grab and THROW windows with your mouse!" << std::endl;
    std::cout << " * New windows are detected automatically." << std::endl;
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "HOLD [ESC] TO EXIT." << std::endl;
    
    Sleep(1500);

    // Get initial work area (screen size minus taskbar)
    SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0);

    POINT cursorPos, prevCursorPos;
    GetCursorPos(&prevCursorPos);

    int updateTimer = 0;

    // === MAIN LOOP ===
    while (true) {
        // Exit on ESC
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) break;

        // --- 1. DETECT NEW WINDOWS ---
        updateTimer++;
        if (updateTimer > UPDATE_INTERVAL) {
            // Update work area (in case taskbar moved)
            SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0);
            
            // Remove closed windows from the list to prevent errors
            windows.erase(std::remove_if(windows.begin(), windows.end(), 
                [](const WindowObj& w) { return !IsWindow(w.hwnd); }), windows.end());

            // Scan for new windows
            EnumWindows(EnumWindowsProc, 0);
            
            updateTimer = 0;
        }

        // --- 2. MOUSE INPUT ---
        GetCursorPos(&cursorPos);
        bool isLButtonDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        
        // Calculate mouse velocity for "throwing"
        float mouseVx = (float)(cursorPos.x - prevCursorPos.x);
        float mouseVy = (float)(cursorPos.y - prevCursorPos.y);
        
        // Check which window is under the mouse
        HWND hoveredHwnd = WindowFromPoint(cursorPos);
        HWND rootHwnd = GetAncestor(hoveredHwnd, GA_ROOT);

        // --- 3. PHYSICS LOOP ---
        for (auto &win : windows) {
            
            // [FIX] Update window dimensions every frame
            // This ensures physics work correctly even if you resize the window
            RECT currentRect;
            if(GetWindowRect(win.hwnd, &currentRect)) {
                win.width = currentRect.right - currentRect.left;
                win.height = currentRect.bottom - currentRect.top;
            }

            // GRAB LOGIC
            if (isLButtonDown && win.hwnd == rootHwnd) {
                win.isBeingHeld = true;
            } else if (!isLButtonDown) {
                // If released, transfer mouse velocity to window (THROW)
                if (win.isBeingHeld) {
                    win.vx = mouseVx;
                    win.vy = mouseVy;
                }
                win.isBeingHeld = false;
            }

            if (win.isBeingHeld) {
                // While holding: Let Windows handle the position, we just track it
                GetWindowRect(win.hwnd, &currentRect);
                win.x = (float)currentRect.left;
                win.y = (float)currentRect.top;
                
                // Reset internal velocity so it doesn't accumulate
                win.vx = 0; 
                win.vy = 0;

            } else {
                // PHYSICS (Not holding)
                win.vy += GRAVITY;
                win.vx *= FRICTION;
                win.vy *= FRICTION;

                // Update Position
                win.x += win.vx;
                win.y += win.vy;

                // --- COLLISIONS ---
                
                // Floor (Taskbar) Collision
                int floorLevel = workArea.bottom; 

                if (win.y + win.height > floorLevel) {
                    win.y = (float)(floorLevel - win.height);
                    
                    // Stop bouncing if velocity is very low (prevents micro-jittering)
                    if (abs(win.vy) < GRAVITY) {
                        win.vy = 0;
                    } else {
                        win.vy = -win.vy * BOUNCE_FACTOR;
                    }
                    
                    // Apply ground friction
                    win.vx *= 0.90f; 
                }

                // Right Wall
                if (win.x + win.width > workArea.right) {
                    win.x = (float)(workArea.right - win.width);
                    win.vx = -win.vx * BOUNCE_FACTOR;
                }

                // Left Wall
                if (win.x < workArea.left) {
                    win.x = (float)workArea.left;
                    win.vx = -win.vx * BOUNCE_FACTOR;
                }

                // Apply new position
                SetWindowPos(win.hwnd, NULL, (int)win.x, (int)win.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
            }
        }

        prevCursorPos = cursorPos;
        Sleep(10); // Run at approx 100 FPS
    }

    return 0;
}