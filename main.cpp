#include <windows.h>
#include <d3d9.h>
#include <string>
#include <vector>
#include <algorithm>

// Подключение ImGui
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx9.h"

// Переменные состояния и настроек
bool g_MenuOpened = false;
bool g_AutoCatchReport = true;   // Включение / Выключение автоловли /arep
bool g_AutoAnswerReport = true;  // Включение / Выключение авто-подбора ответа
int  g_ActiveTab = 0;             // Текущая вкладка слева

char g_LastReportText[256] = "Ожидание первого репорта...";
char g_SuggestedAnswer[256] = "";

// Адрес модуля samp.dll
uintptr_t g_dwSAMP = 0;

// Оригинальные функции
typedef HRESULT(APIENTRY* EndScene_t)(LPDIRECT3DDEVICE9);
EndScene_t oEndScene = NULL;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
WNDPROC oWndProc = NULL;

// Тип функции обработчика команд SAMP (/att)
typedef void(__cdecl* CMDPROC)(const char* param);

// -------------------------------------------------------------
// Регистрация команды /att в клиент SAMP
// -------------------------------------------------------------
void AddClientCommand(const char* cmdName, CMDPROC function) {
    if (!g_dwSAMP) g_dwSAMP = (uintptr_t)GetModuleHandleA("samp.dll");
    if (!g_dwSAMP) return;

    // Вызов метода Input->AddCommand
    typedef void(__thiscall* AddCmd_t)(void* pInput, const char* szCmd, CMDPROC pFunc);
    
    void** ppInput = (void**)(g_dwSAMP + 0x21A0E0); // Pointer to Input (R1)
    if (ppInput && *ppInput) {
        AddCmd_t AddCmd = (AddCmd_t)(g_dwSAMP + 0x65AD0); // Адрес AddCommand
        AddCmd(*ppInput, cmdName, function);
    }
}

// Колбэк-функция, которая срабатывает при вводе /att в чат
void __cdecl Cmd_Att_Handler(const char* param) {
    g_MenuOpened = !g_MenuOpened;
}

// -------------------------------------------------------------
// Функция отправки команды в серверный чат (SAMP/CRMP)
// -------------------------------------------------------------
void SendServerCommand(const char* cmd) {
    if (!g_dwSAMP) g_dwSAMP = (uintptr_t)GetModuleHandleA("samp.dll");
    if (!g_dwSAMP) return;

    typedef void(__thiscall* SendCmd_t)(void* pInput, const char* szCmd);
    
    void** ppInput = (void**)(g_dwSAMP + 0x21A0E0);
    if (ppInput && *ppInput) {
        SendCmd_t SendCmd = (SendCmd_t)(g_dwSAMP + 0x65C60);
        SendCmd(*ppInput, cmd);
    }
}

// -------------------------------------------------------------
// Перехват сообщения из чата (Автоловля /arep + Автоответ)
// -------------------------------------------------------------
void ProcessChatPacket(const char* msg) {
    if (!msg) return;
    std::string text(msg);

    bool isReport = (text.find("[Репорт]") != std::string::npos || 
                     text.find("Вопрос от") != std::string::npos ||
                     text.find("[Жалоба]") != std::string::npos);

    if (isReport) {
        // 1. Автоловля тумблером
        if (g_AutoCatchReport) {
            SendServerCommand("/arep");
        }

        // 2. Генерация ответа
        if (g_AutoAnswerReport) {
            strcpy_s(g_LastReportText, msg);

            std::string lowerStr = text;
            std::transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), ::tolower);

            if (lowerStr.find("завест") != std::string::npos || lowerStr.find("мотор") != std::string::npos || lowerStr.find("двигател") != std::string::npos) {
                strcpy_s(g_SuggestedAnswer, "Приветствую! Нажмите клавишу 'K' или введите /engine.");
            } 
            else if (lowerStr.find("инвентар") != std::string::npos || lowerStr.find("инв") != std::string::npos) {
                strcpy_s(g_SuggestedAnswer, "Приветствую! Инвентарь открывается на 'I' или /inv.");
            } 
            else if (lowerStr.find("дм") != std::string::npos || lowerStr.find("dm") != std::string::npos || lowerStr.find("убил") != std::string::npos) {
                strcpy_s(g_SuggestedAnswer, "Приветствую! Напишите жалобу на форум или мы начали слежку.");
            } 
            else {
                strcpy_s(g_SuggestedAnswer, "Приветствую! Уточните ваш вопрос, пожалуйста.");
            }
        }
    }
}

// -------------------------------------------------------------
// Фиолетовый стиль ImGui
// -------------------------------------------------------------
void SetupGozhelnikovTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 12.0f;
    style.ItemSpacing = ImVec2(10, 8);
    style.WindowPadding = ImVec2(12, 12);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]             = ImVec4(0.08f, 0.02f, 0.12f, 0.96f);
    colors[ImGuiCol_ChildBg]              = ImVec4(0.05f, 0.01f, 0.08f, 0.85f);
    colors[ImGuiCol_Border]               = ImVec4(0.25f, 0.10f, 0.35f, 0.50f);
    colors[ImGuiCol_Text]                 = ImVec4(0.92f, 0.92f, 0.95f, 1.00f);
    colors[ImGuiCol_FrameBg]              = ImVec4(0.20f, 0.08f, 0.28f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.35f, 0.12f, 0.50f, 1.00f);
    colors[ImGuiCol_FrameBgActive]        = ImVec4(0.50f, 0.15f, 0.70f, 1.00f);
    colors[ImGuiCol_CheckMark]            = ImVec4(0.85f, 0.30f, 1.00f, 1.00f);
    colors[ImGuiCol_Button]               = ImVec4(0.22f, 0.08f, 0.32f, 1.00f);
    colors[ImGuiCol_ButtonHovered]        = ImVec4(0.40f, 0.15f, 0.55f, 1.00f);
    colors[ImGuiCol_ButtonActive]         = ImVec4(0.55f, 0.20f, 0.75f, 1.00f);
    colors[ImGuiCol_Header]               = ImVec4(0.35f, 0.12f, 0.50f, 1.00f);
    colors[ImGuiCol_HeaderHovered]        = ImVec4(0.45f, 0.15f, 0.65f, 1.00f);
    colors[ImGuiCol_HeaderActive]         = ImVec4(0.60f, 0.20f, 0.80f, 1.00f);
}

// -------------------------------------------------------------
// Перехват клавиши открытия меню (F2) + ввод /att
// -------------------------------------------------------------
LRESULT CALLBACK WndProcHook(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_KEYDOWN && wParam == VK_F2) {
        g_MenuOpened = !g_MenuOpened;
        return true;
    }

    if (g_MenuOpened) {
        ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);
        return true;
    }

    return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
}

// -------------------------------------------------------------
// Рендер меню (D3D9 Hook)
// -------------------------------------------------------------
HRESULT APIENTRY hkEndScene(LPDIRECT3DDEVICE9 pDevice) {
    static bool init = false;
    if (!init) {
        D3DDEVICE_CREATION_PARAMETERS params;
        pDevice->GetCreationParameters(&params);
        oWndProc = (WNDPROC)SetWindowLongPtr(params.hFocusWindow, GWLP_WNDPROC, (LONG_PTR)WndProcHook);

        ImGui::CreateContext();
        ImGui_ImplWin32_Init(params.hFocusWindow);
        ImGui_ImplDX9_Init(pDevice);
        SetupGozhelnikovTheme();

        // Регистрируем команду /att при первом рендере
        AddClientCommand("att", Cmd_Att_Handler);

        init = true;
    }

    if (g_MenuOpened) {
        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowSize(ImVec2(740, 430), ImGuiCond_FirstUseEver);
        ImGui::Begin("Gozhelnikov Tools", &g_MenuOpened, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

        // --- ЛЕВАЯ ПАНЕЛЬ ---
        ImGui::BeginChild("Sidebar", ImVec2(190, 0), true);
        
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.85f, 0.30f, 1.00f, 1.0f), "  Gozhelnikov Tools");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Selectable("  [*] Основное", g_ActiveTab == 0)) g_ActiveTab = 0;
        if (ImGui::Selectable("  [?] Репорт [Ответы]", g_ActiveTab == 1)) g_ActiveTab = 1;
        if (ImGui::Selectable("  [#] Быстрые команды", g_ActiveTab == 2)) g_ActiveTab = 2;
        if (ImGui::Selectable("  [i] Автор скрипта", g_ActiveTab == 3)) g_ActiveTab = 3;

        ImGui::EndChild();

        ImGui::SameLine();

        // --- ПРАВАЯ ЧАСТЬ ---
        ImGui::BeginChild("ContentArea", ImVec2(0, 0), true);

        if (g_ActiveTab == 0 || g_ActiveTab == 1) {
            ImGui::TextColored(ImVec4(0.85f, 0.30f, 1.00f, 1.0f), "Управление автоловлей и репортами (Активация: /att или F2)");
            ImGui::Separator();
            ImGui::Spacing();

            // ТУМБЛЕР 1: Автоловля /arep
            ImGui::Checkbox("Автоловля репорта (/arep)", &g_AutoCatchReport);
            ImGui::SameLine();
            ImGui::TextDisabled("(?) При обнаружении сообщения репорта шлёт /arep");

            // ТУМБЛЕР 2: Авто-ответчик
            ImGui::Checkbox("Автоподбор ответа на вопрос", &g_AutoAnswerReport);

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            // ПОЛЯ МОНИТОРИНГА РЕПОРТА
            ImGui::Text("Последний полученный репорт:");
            ImGui::InputText("##last_report", g_LastReportText, sizeof(g_LastReportText), ImGuiInputTextFlags_ReadOnly);

            ImGui::Spacing();

            ImGui::Text("Сформированный ответ игроку:");
            ImGui::InputText("##suggested_ans", g_SuggestedAnswer, sizeof(g_SuggestedAnswer));

            ImGui::Spacing();

            if (ImGui::Button("Отправить ответ в чат", ImVec2(220, 32))) {
                if (strlen(g_SuggestedAnswer) > 0) {
                    std::string cmd = "/pm " + std::string(g_SuggestedAnswer);
                    SendServerCommand(cmd.c_str());
                }
            }
        } 
        else if (g_ActiveTab == 3) {
            ImGui::Text("Gozhelnikov Tools v1.0 [ASI Edition]");
            ImGui::Text("Команда открытия меню в чате: /att");
        }

        ImGui::EndChild();

        ImGui::End();

        ImGui::EndFrame();
        ImGui::Render();
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    }

    return oEndScene(pDevice);
}

// -------------------------------------------------------------
// Входная точка ASI
// -------------------------------------------------------------
DWORD WINAPI MainASIThread(LPVOID lpParam) {
    while (GetModuleHandleA("d3d9.dll") == NULL) Sleep(100);

    IDirect3D9* pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    D3DPRESENT_PARAMETERS d3dpp = { 0 };
    d3dpp.Windowed = TRUE;
    d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    d3dpp.hDeviceWindow = GetForegroundWindow();

    IDirect3DDevice9* pDevice = NULL;
    pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, d3dpp.hDeviceWindow, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3dpp, &pDevice);

    void** vTable = *(void***)pDevice;
    oEndScene = (EndScene_t)vTable[42];

    DWORD oldProtect;
    VirtualProtect(&vTable[42], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
    vTable[42] = &hkEndScene;
    VirtualProtect(&vTable[42], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);

    pDevice->Release();
    pD3D->Release();
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        CreateThread(NULL, 0, MainASIThread, NULL, 0, NULL);
    }
    return TRUE;
}