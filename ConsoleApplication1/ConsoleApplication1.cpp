#include <windows.h>
#include <iostream>
using namespace std;

#define USE_CS 0 // 1 - с критической секцией, 0 - без неё
#define MAX_LOGS 1000
#define MAX_TEXT 128

struct LogRecord {
    DWORD threadId;
    int priority;
    DWORD tick;
    char message[MAX_TEXT];
};

struct LogBuffer {
    LogRecord records[MAX_LOGS];
    LONG index;
};

LogBuffer lb;
CRITICAL_SECTION cs;
bool volatile stopFlag = false;
int written[3];

DWORD WINAPI Logger(LPVOID p) {
    int* num = (int*)p;//p - адрес номера потока
    int n = *num; //берем номер по адресу
    srand(GetCurrentThreadId());

    while (!stopFlag) {
        if (USE_CS) EnterCriticalSection(&cs);

        int i = lb.index;
        if (i < MAX_LOGS) {
            lb.records[i].threadId = GetCurrentThreadId();
            lb.records[i].priority = GetThreadPriority(GetCurrentThread());
            lb.records[i].tick = GetTickCount();
            sprintf_s(lb.records[i].message, "запись %d от T%d", written[n] + 1, n + 1);
            lb.index++;
            written[n]++;
        }

        if (USE_CS) LeaveCriticalSection(&cs);
        Sleep(100 - (rand() % 91));
    }
    return 0;
}

DWORD WINAPI Observer(LPVOID p) {
    while (!stopFlag) {
        if (USE_CS) EnterCriticalSection(&cs);

        int start = lb.index - 5;
        if (start < 0) start = 0;

        cout << "========== ЖУРНАЛ ==========" << endl;
        for (int i = start; i < lb.index && i < MAX_LOGS; i++) {
            cout << "ID потока: " << lb.records[i].threadId
                << " | Приоритет: " << lb.records[i].priority
                << " | Время: " << lb.records[i].tick
                << " | " << lb.records[i].message << endl;
        }

        if (USE_CS) LeaveCriticalSection(&cs);
        Sleep(100);
    }
    return 0;
}

int main() {
    setlocale(LC_ALL, "rus");

    if (!SetProcessAffinityMask(GetCurrentProcess(), 1)) {
        cout << "Ошибка SetProcessAffinityMask" << endl;
        return 1;
    }
    InitializeCriticalSection(&cs);

    int num[3] = { 0, 1, 2 };
    DWORD id[3];
    HANDLE h[4];

    // потоки создаются остановленными, чтобы сначала задать приоритет
    h[0] = CreateThread(NULL, 0, Logger, &num[0], CREATE_SUSPENDED, &id[0]);
    h[1] = CreateThread(NULL, 0, Logger, &num[1], CREATE_SUSPENDED, &id[1]);
    h[2] = CreateThread(NULL, 0, Logger, &num[2], CREATE_SUSPENDED, &id[2]);
    h[3] = CreateThread(NULL, 0, Observer, NULL, CREATE_SUSPENDED, NULL);

    for (int i = 0; i < 4; i++) {
        if (h[i] == NULL) {
            cout << "Ошибка создания потока" << endl;
            return 1;
        }
    }

    SetThreadPriority(h[0], THREAD_PRIORITY_HIGHEST);
    SetThreadPriority(h[1], THREAD_PRIORITY_NORMAL);
    SetThreadPriority(h[2], THREAD_PRIORITY_BELOW_NORMAL);
    SetThreadPriority(h[3], THREAD_PRIORITY_LOWEST);

    for (int i = 0; i < 4; i++) ResumeThread(h[i]);
    while (lb.index < MAX_LOGS) Sleep(100);
    stopFlag = true;
    WaitForMultipleObjects(4, h, TRUE, INFINITE);

    int inJournal = 0;
    for (int i = 0; i < lb.index && i < MAX_LOGS; i++) {
        if (lb.records[i].threadId == id[0] ||
            lb.records[i].threadId == id[1] ||
            lb.records[i].threadId == id[2]) inJournal++;
    }

    cout << "\n========== РЕЗУЛЬТАТЫ ==========" << endl;
    cout << "T1: " << written[0] << endl;
    cout << "T2: " << written[1] << endl;
    cout << "T3: " << written[2] << endl;
    cout << "Всего: " << written[0] + written[1] + written[2] << endl;
    cout << "Записей в журнале: " << inJournal << endl;
    cout << "================================" << endl;

    for (int i = 0; i < 4; i++) CloseHandle(h[i]);
    DeleteCriticalSection(&cs);
    return 0;
}   