#include <windows.h>
#include <iostream>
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
HANDLE semaphore = NULL;
HANDLE threads[MAX_CLIENTS + 1];
CRITICAL_SECTION cs;

DWORD totalWaitTime = 0;
DWORD totalWorkTime = 0;

DWORD WINAPI Visitor(LPVOID param) {
    int num = (int)param;

    Sleep(num * 10);

    DWORD time = GetTickCount();

    EnterCriticalSection(&cs);
    club.clients[num].threadId = GetCurrentThreadId();
    club.clients[num].arriveTick = time;
    LeaveCriticalSection(&cs);

    cout << "Посетитель :" << num + 1 << " пришел" << endl;

    DWORD waitStart = GetTickCount();
    DWORD result = WaitForSingleObject(semaphore, WAIT_TIMEOUT_MS);
    DWORD waitTime = GetTickCount() - waitStart;

    if (result == WAIT_OBJECT_0) {
        time = GetTickCount();

        EnterCriticalSection(&cs);
        club.clients[num].startTick = time;
        club.clients[num].served = true;
        club.currentVisitors++;
        if (club.currentVisitors > club.maxVisitors) club.maxVisitors = club.currentVisitors;
        totalWaitTime += waitTime;
        LeaveCriticalSection(&cs);

        cout << "Посетитель :" << num + 1 << " сел за компьютер, свободно: " << CLUB_CAPACITY - club.currentVisitors << endl;

        int work = 2000 + (rand() % 3001);
        cout << "Посетитель :" << num + 1 << " будет сидеть " << work << " мс" << endl;
        Sleep(work);
        time = GetTickCount();
        EnterCriticalSection(&cs);
        club.clients[num].endTick = time;
        club.currentVisitors--;
        club.servedCount++;
        totalWorkTime += work;
        LeaveCriticalSection(&cs);

        cout << "Посетитель: " << num + 1 << " ушел (просидел " << work << " мс)" << endl;
        ReleaseSemaphore(semaphore, 1, NULL);
    }
    else {
        EnterCriticalSection(&cs);
        club.clients[num].timeout = true;
        club.timeoutCount++;
        totalWaitTime += waitTime;
        LeaveCriticalSection(&cs);

        cout << "Посетитель: " << num + 1 << " ушел, не дождавшись компьютера" << endl;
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
        cout << "Сейчас в клубе: " << club.currentVisitors << endl;
        cout << "Обслужено: " << club.servedCount << endl;
        cout << "Ушло не поигравши: " << club.timeoutCount << endl;
        cout << "Максимум было: " << club.maxVisitors << endl;
        cout << "Осталось ждать: " << (MAX_CLIENTS - club.servedCount - club.timeoutCount) << endl;

        LeaveCriticalSection(&cs);
    }
    cout << "\nНаблюдатель завершил работу" << endl;
    return 0;
}

int main() {
    setlocale(LC_ALL, "RUS");
    InitializeCriticalSection(&cs);

    semaphore = CreateSemaphore(NULL, CLUB_CAPACITY, CLUB_CAPACITY, NULL);
    if (semaphore == NULL) {
        cout << "Ошибка создания семафора" << endl;
        return 1;
    }
    cout << "КОМПЬЮТЕРНЫЙ КЛУБ" << endl;
    cout << "Компьютеров: " << CLUB_CAPACITY << endl;
    cout << "Посетителей: " << MAX_CLIENTS << endl;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        threads[i] = CreateThread(NULL, 0, Visitor, (LPVOID)i, 0, NULL);

        if (i < 8) {
            SetThreadPriority(threads[i], THREAD_PRIORITY_NORMAL);
            cout << "Посетитель " << i + 1 << " (обычный) создан" << endl;
        }
        else if (i < 16) {
            SetThreadPriority(threads[i], THREAD_PRIORITY_BELOW_NORMAL);
            cout << "Посетитель " << i + 1 << " (низкий) создан" << endl;
        }
        else {
            SetThreadPriority(threads[i], THREAD_PRIORITY_HIGHEST);
            cout << "Посетитель " << i + 1 << " (высокий) создан" << endl;
        }

        Sleep(10);
    }

    threads[MAX_CLIENTS] = CreateThread(NULL, 0, Observer, NULL, 0, NULL);
    SetThreadPriority(threads[MAX_CLIENTS], THREAD_PRIORITY_LOWEST);
    cout << "\nНаблюдатель (низкий приоритет) создан" << endl;

    WaitForMultipleObjects(MAX_CLIENTS + 1, threads, TRUE, INFINITE);
    for (int i = 0; i < MAX_CLIENTS + 1; i++) {
        CloseHandle(threads[i]);
    }
    CloseHandle(semaphore);
    DeleteCriticalSection(&cs);

    cout << "\n" << endl;
    cout << "ИТОГИ" << endl;
    cout << "Всего посетителей: " << MAX_CLIENTS << endl;
    cout << "Поигравших: " << club.servedCount << endl;
    cout << "Ушло не поигравших: " << club.timeoutCount << endl;
    cout << "Максимум в клубе: " << club.maxVisitors << endl;

    if (club.servedCount > 0) {
        cout << "Среднее время ожидания: " << totalWaitTime / club.servedCount << " мс" << endl;
        cout << "Среднее время обслуживания: " << totalWorkTime / club.servedCount << " мс" << endl;
    }
    cout << "\nНе дождались свободного места: " << endl;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (club.clients[i].timeout) {
            cout << "  Посетитель " << i + 1 << endl;
        }
    }
    return 0;
}