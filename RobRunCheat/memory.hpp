// language: C++, file: memory.hpp
#pragma once
#include <windows.h>
#include <string>
#include <cstdio>
#include <cstring>
#include <vector>

// Структура вынесена наружу, чтобы компилятор видел её везде
struct WinDrvRequest {
    ULONG   magic, op, pid;
    LONG    status;
    ULONG64 address, size, result;
    WCHAR   module[64];
    UCHAR   buffer[0x800];
};

class Memory {
public:
    HANDLE hMap = NULL;
    HANDLE hReq = NULL;
    HANDLE hResp = NULL;
    void* sharedMem = nullptr;
    DWORD pid = 0;
    uintptr_t base = 0;

    bool init(DWORD target_pid) {
        pid = target_pid;
        hMap = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, L"Global\\WinDrvSharedMem");
        if (!hMap) return false;
        sharedMem = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, 0x1000);
        hReq = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Global\\WinDrvReqEvent");
        hResp = OpenEventW(SYNCHRONIZE, FALSE, L"Global\\WinDrvRespEvent");

        base = get_base(L"GameAssembly.dll");
        return base != 0;
    }

    template<typename T>
    T read(uintptr_t addr) {
        T out{};
        if (!addr || !sharedMem) return out;
        WinDrvRequest* req = (WinDrvRequest*)sharedMem;
        req->magic = 0x57445256; req->op = 1; req->pid = pid;
        req->address = addr; req->size = sizeof(T);
        SetEvent(hReq);
        WaitForSingleObject(hResp, 1000);
        if (req->status == 0) memcpy(&out, req->buffer, sizeof(T));
        return out;
    }

    uintptr_t get_base(const std::wstring& module) {
        if (!sharedMem) return 0;
        WinDrvRequest* req = (WinDrvRequest*)sharedMem;
        req->magic = 0x57445256; req->op = 3; req->pid = pid; req->size = 0;
        wcscpy_s(req->module, module.c_str());
        SetEvent(hReq);
        WaitForSingleObject(hResp, 1000);
        return req->status == 0 ? req->result : 0;
    }
};