#include "../StdAfx.h"
#include "../Resource.h"
#include "../MainFrm.h"
#include "../ChildFrm.h"
#include "../the_connector_chatDoc.h"
#include "../the_connector_chatView.h"
#include <stdio.h>

// This executable links the actual view, document, and frame implementations,
// but deliberately uses its own CWinApp rather than the product application.
// Its parent frame stays hidden, and all profile writes go to a unique test key.
class CViewTestApplication : public CWinApp
{
public:
    void SetTestRegistryKey(const CString& key) { SetRegistryKey(key); }
};
static CViewTestApplication testApplication;
static int checks = 0;
static CString generatedRegistryKey;
static CMainFrame* mainFrame = NULL;

static void Check(BOOL condition, LPCSTR description)
{
    ++checks;
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        throw 1;
    }
}

static void PumpMessages()
{
    MSG message;
    while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE))
    {
        if (message.message != WM_QUIT &&
            !testApplication.PreTranslateMessage(&message))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
    }
}

static CString Text(CWnd* parent, int id)
{
    CString text;
    parent->GetDlgItem(id)->GetWindowText(text);
    return text;
}

static void Click(CWnd* view, int id)
{
    CWnd* button = view->GetDlgItem(id);
    view->SendMessage(WM_COMMAND, MAKEWPARAM(id, BN_CLICKED),
                      (LPARAM)button->GetSafeHwnd());
}

static void WaitForReply(CWnd* view)
{
    DWORD started = GetTickCount();
    while (!view->GetDlgItem(IDC_CHAT_SEND)->IsWindowEnabled())
    {
        PumpMessages();
        if (GetTickCount() - started >= 10000UL)
            Check(FALSE, "reply finishes within the test deadline");
        Sleep(5);
    }
    PumpMessages();
}

static void StartRequest(CWnd* view, const CString& endpoint, LPCSTR message)
{
    view->GetDlgItem(IDC_CHAT_ENDPOINT)->SetWindowText(endpoint);
    view->GetDlgItem(IDC_CHAT_MODEL)->SetWindowText("connector-demo");
    view->GetDlgItem(IDC_CHAT_MESSAGE)->SetWindowText(message);
    Click(view, IDC_CHAT_SEND);
    Check(!view->GetDlgItem(IDC_CHAT_SEND)->IsWindowEnabled(), "Send disables during a request");
    Check(!view->GetDlgItem(IDC_CHAT_ENDPOINT)->IsWindowEnabled(), "endpoint disables during a request");
    Check((view->GetDlgItem(IDC_CHAT_MESSAGE)->GetStyle() & ES_READONLY) != 0,
          "message becomes read-only during a request");
}

static LONG DeleteTestBranch(const CString& path)
{
    // This helper is only called on the unique branch constructed below.
    HKEY key = NULL;
    LONG result = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ | KEY_WRITE, &key);
    if (result == ERROR_FILE_NOT_FOUND)
        return ERROR_SUCCESS;
    if (result != ERROR_SUCCESS)
        return result;
    for (;;)
    {
        char name[256];
        DWORD length = sizeof(name);
        result = RegEnumKeyExA(key, 0, name, &length, NULL, NULL, NULL, NULL);
        if (result == ERROR_NO_MORE_ITEMS)
            break;
        if (result != ERROR_SUCCESS)
        {
            RegCloseKey(key);
            return result;
        }
        result = DeleteTestBranch(path + "\\" + name);
        if (result != ERROR_SUCCESS)
        {
            RegCloseKey(key);
            return result;
        }
    }
    RegCloseKey(key);
    return RegDeleteKeyA(HKEY_CURRENT_USER, path);
}

static void Setup(const CString& base)
{
    CString unique;
    unique.Format("The Connector Chat Tests\\view-%lu-%lu",
                  GetCurrentProcessId(), GetTickCount());
    CString candidateKey = "Software\\" + unique;
    HKEY existing = NULL;
    LONG result = RegOpenKeyExA(HKEY_CURRENT_USER, candidateKey, 0,
                               KEY_READ, &existing);
    if (existing != NULL)
        RegCloseKey(existing);
    Check(result == ERROR_FILE_NOT_FOUND, "the generated registry key does not already exist");
    generatedRegistryKey = candidateKey;
    testApplication.SetTestRegistryKey(unique);

    mainFrame = new CMainFrame;
    testApplication.m_pMainWnd = mainFrame;
    Check(mainFrame->LoadFrame(IDR_MAINFRAME, WS_OVERLAPPEDWINDOW), "real main frame loads resources");
    CMultiDocTemplate* documentTemplate = new CMultiDocTemplate(IDR_CHATTYPE,
        RUNTIME_CLASS(CTheConnectorChatDoc), RUNTIME_CLASS(CChildFrame),
        RUNTIME_CLASS(CTheConnectorChatView));
    testApplication.AddDocTemplate(documentTemplate);
    CDocument* document = documentTemplate->OpenDocumentFile(NULL);
    Check(document != NULL, "real document template creates a chat document");
    POSITION position = document->GetFirstViewPosition();
    CView* view = position == NULL ? NULL : document->GetNextView(position);
    Check(view != NULL && view->IsKindOf(RUNTIME_CLASS(CTheConnectorChatView)),
          "the real chat view is created");
    PumpMessages();
    Check(!mainFrame->IsWindowVisible(), "the test main frame stays hidden");
    Check(view->GetParentFrame()->IsZoomed(), "the chat child frame maximizes automatically");
    Check((view->GetDlgItem(IDC_CHAT_HISTORY)->GetStyle() & ES_READONLY) != 0,
          "conversation output is read-only plain text");
    Check((view->GetDlgItem(IDC_CHAT_MESSAGE)->GetStyle() & ES_WANTRETURN) != 0,
          "the message control accepts multiple lines");

    const char* firstMessage = "first line\r\nsecond line";
    StartRequest(view, base + "/first", firstMessage);
    WaitForReply(view);
    CString history = Text(view, IDC_CHAT_HISTORY);
    Check(history.Find("You:\r\nfirst line\r\nsecond line") != -1,
          "multiline user text is shown in the conversation");
    Check(history.Find("AI:\r\nLiteral <b>reply</b>\r\n\"quoted\" caf") != -1,
          "AI markup, quotes, and newlines are displayed literally");
    Check(Text(view, IDC_CHAT_MESSAGE).IsEmpty(), "successful request clears the multiline input");
    Check((view->GetDlgItem(IDC_CHAT_MESSAGE)->GetStyle() & ES_READONLY) == 0,
          "the message control becomes editable after a reply");

    StartRequest(view, base + "/second", "second turn");
    WaitForReply(view);
    Check(Text(view, IDC_CHAT_HISTORY).Find("AI:\r\nSecond answer.") != -1,
          "the second request includes the prior user and AI history");

    StartRequest(view, base + "/failure", "please fail");
    WaitForReply(view);
    Check(Text(view, IDC_CHAT_MESSAGE) == "please fail", "failed request preserves its input for retry");
    Check(Text(view, IDC_CHAT_HISTORY).Find("Error:\r\nThe bridge returned HTTP 400. fixture refused") != -1,
          "HTTP failure is shown as a plain text error");
    StartRequest(view, base + "/retry", "retry after failure");
    WaitForReply(view);
    Check(Text(view, IDC_CHAT_HISTORY).Find("AI:\r\nRetry worked.") != -1,
          "a failed turn is excluded from the retry's request history");

    Click(view, IDC_CHAT_NEW);
    Check(Text(view, IDC_CHAT_HISTORY).IsEmpty() && Text(view, IDC_CHAT_MESSAGE).IsEmpty(),
          "New chat clears the visible conversation and input");
    StartRequest(view, base + "/fresh", "fresh");
    WaitForReply(view);
    history = Text(view, IDC_CHAT_HISTORY);
    Check(history.Find("AI:\r\nFresh answer.") != -1 && history.Find("first line") == -1,
          "New chat starts with clean request and display history");

    Click(view, IDC_CHAT_NEW);
    StartRequest(view, base + "/delay", "close during reply");
    HWND oldViewWindow = view->GetSafeHwnd();
    CFrameWnd* child = view->GetParentFrame();
    Check(child->DestroyWindow(), "the child frame closes during an in-flight request");
    Check(!IsWindow(oldViewWindow), "the closed chat view has been destroyed");
    // Keep the process alive beyond the fixture's 250ms reply delay, pumping
    // messages so a dangling timer or window callback would also be exercised.
    DWORD started = GetTickCount();
    while (GetTickCount() - started < 1000UL)
    {
        PumpMessages();
        Sleep(5);
    }
    Check(IsWindow(mainFrame->GetSafeHwnd()), "a delayed worker completes after the view closes safely");
}

int main(int argc, char** argv)
{
    if (!AfxWinInit(GetModuleHandle(NULL), NULL, GetCommandLine(), 0) ||
        !AfxOleInit() || !AfxSocketInit())
        return 2;
    if (argc != 2)
    {
        fprintf(stderr, "Usage: chat_view_tests.exe http://127.0.0.1:port\n");
        return 2;
    }
    int result = 0;
    try
    {
        Setup(argv[1]);
    }
    catch (CException* exception)
    {
        exception->Delete();
        fprintf(stderr, "FAIL: MFC exception in view test\n");
        result = 1;
    }
    catch (...)
    {
        result = 1;
    }
    if (mainFrame != NULL && IsWindow(mainFrame->GetSafeHwnd()))
        mainFrame->DestroyWindow();
    mainFrame = NULL;
    testApplication.m_pMainWnd = NULL;
    AfxOleTerm(FALSE);
    if (!generatedRegistryKey.IsEmpty())
    {
        LONG cleanup = DeleteTestBranch(generatedRegistryKey);
        if (cleanup != ERROR_SUCCESS)
        {
            fprintf(stderr, "FAIL: cleanup of the generated test key returned %ld\n", cleanup);
            result = 1;
        }
    }
    if (result == 0)
        printf("Passed %d native chat-view checks.\n", checks);
    return result;
}
