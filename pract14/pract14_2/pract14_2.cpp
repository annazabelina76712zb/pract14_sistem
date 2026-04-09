#include <windows.h>
#include <iostream>
#include <stdlib.h>
#include <locale>
#include <time.h>
using namespace std;

#define MAX_CLIENTS 20
#define CLUB_CAPACITY 4
#define WAIT_TIMEOUT_MS 3000

struct ClientRecord {
    DWORD threadId;
    DWORD arriveTick;
    DWORD startTick;
    DWORD endTick;
    BOOL served;
    BOOL timeout;
};

struct ClubState {
    ClientRecord clients[MAX_CLIENTS];
    LONG currentVisitors;
    LONG maxVisitors;
    LONG servedCount;
    LONG timeoutCount;
};

ClubState club = { 0 };
HANDLE threads[MAX_CLIENTS + 1];
CRITICAL_SECTION cs;

DWORD WINAPI Visitor(LPVOID param) {
    int num = (int)param;
    DWORD workTime = 2000 + (rand() % 3001);
    Sleep(num * 10);
    DWORD now = GetTickCount();
    EnterCriticalSection(&cs);
    club.clients[num].threadId = GetCurrentThreadId();
    club.clients[num].arriveTick = now;
    LeaveCriticalSection(&cs);

    cout << "Посетитель #" << num + 1 << " пришёл" << endl;

    DWORD waitStart = GetTickCount();
    BOOL gotPlace = FALSE;

    while (GetTickCount() - waitStart < WAIT_TIMEOUT_MS) {
        if (club.currentVisitors < CLUB_CAPACITY) {
            club.currentVisitors++;
            if (club.currentVisitors > club.maxVisitors)
                club.maxVisitors = club.currentVisitors;
            gotPlace = TRUE;
            break;
        }
        Sleep(1);
    }

    if (gotPlace) {
        now = GetTickCount();

        EnterCriticalSection(&cs);
        club.clients[num].startTick = now;
        club.clients[num].served = TRUE;
        LeaveCriticalSection(&cs);

        cout << "Посетитель #" << num + 1 << " сел за компьютер" << endl;

        Sleep(workTime);

        now = GetTickCount();

        EnterCriticalSection(&cs);
        club.clients[num].endTick = now;
        club.currentVisitors--;
        club.servedCount++;
        LeaveCriticalSection(&cs);

        cout << "Посетитель #" << num + 1 << " ушёл (сидел " << workTime << " мс)" << endl;
    }
    else {
        EnterCriticalSection(&cs);
        club.clients[num].timeout = TRUE;
        club.timeoutCount++;
        LeaveCriticalSection(&cs);

        cout << "Посетитель #" << num + 1 << " ушёл, не дождавшись" << endl;
    }

    return 0;
}

DWORD WINAPI Observer(LPVOID param) {
    while (true) {
        Sleep(500);

        EnterCriticalSection(&cs);
        if (club.servedCount + club.timeoutCount == MAX_CLIENTS) {
            LeaveCriticalSection(&cs);
            break;
        }

        cout << "\nНАБЛЮДАТЕЛЬ " << endl;
        cout << "Занято мест: " << club.currentVisitors << endl;
        cout << "Обслужено: " << club.servedCount << endl;
        cout << "Ушло по таймауту: " << club.timeoutCount << endl;
        cout << "Максимум мест было: " << club.maxVisitors << endl;

        LeaveCriticalSection(&cs);
    }

    cout << "Наблюдатель завершил работу" << endl;
    return 0;
}

int main() {
    setlocale(0, "RUS");
    srand(GetTickCount());

    InitializeCriticalSection(&cs);

    cout << "КОМПЬЮТЕРНЫЙ КЛУБ" << endl;
    cout << "Компьютеров: " << CLUB_CAPACITY << endl;
    cout << "Посетителей: " << MAX_CLIENTS << endl;


    for (int i = 0; i < MAX_CLIENTS; i++) {
        threads[i] = CreateThread(NULL, 0, Visitor, (LPVOID)i, 0, NULL);

        if (i < 8)
            SetThreadPriority(threads[i], THREAD_PRIORITY_NORMAL);
        else if (i < 16)
            SetThreadPriority(threads[i], THREAD_PRIORITY_BELOW_NORMAL);
        else
            SetThreadPriority(threads[i], THREAD_PRIORITY_HIGHEST);
    }

    threads[MAX_CLIENTS] = CreateThread(NULL, 0, Observer, NULL, 0, NULL);
    SetThreadPriority(threads[MAX_CLIENTS], THREAD_PRIORITY_LOWEST);

    WaitForMultipleObjects(MAX_CLIENTS + 1, threads, TRUE, INFINITE);

    for (int i = 0; i < MAX_CLIENTS + 1; i++)
        CloseHandle(threads[i]);

    DeleteCriticalSection(&cs);

    cout << "\nИТОГИ" << endl;
    cout << "Обслужено: " << club.servedCount << endl;
    cout << "Ушло по таймауту: " << club.timeoutCount << endl;
    cout << "Максимум одновременно: " << club.maxVisitors << endl;

    if (club.maxVisitors > CLUB_CAPACITY) {
        cout << "\nОШИБКА: максимум (" << club.maxVisitors
            << ") > " << CLUB_CAPACITY  << endl;
    }

    cout << "\nНе дождались свободного места: " << endl;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (club.clients[i].timeout)
            cout << "Посетитель :" << i + 1 << endl;
    }

    return 0;
}