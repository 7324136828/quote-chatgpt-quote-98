#include "stdafx.h"
#include "the_connector_chat.h"
#include "the_connector_chatDoc.h"
#include "the_connector_chatView.h"
#include "HttpChatClient.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

static const int CHAT_DISPLAY_LIMIT = 30000;
static const int CHAT_REPLY_LIMIT = 28000;
static const unsigned int CHAT_REQUEST_LIMIT = 128 * 1024;

IMPLEMENT_DYNCREATE(CTheConnectorChatView, CView)
BEGIN_MESSAGE_MAP(CTheConnectorChatView, CView)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_WM_SETFOCUS()
    ON_WM_DESTROY()
    ON_WM_TIMER()
    ON_BN_CLICKED(IDC_CHAT_SEND, OnSend)
    ON_BN_CLICKED(IDC_CHAT_NEW, OnNewChat)
    ON_COMMAND(ID_CHAT_SEND, OnSend)
    ON_COMMAND(ID_CHAT_NEW, OnNewChat)
    ON_UPDATE_COMMAND_UI(ID_CHAT_SEND, OnUpdateChatCommand)
    ON_UPDATE_COMMAND_UI(ID_CHAT_NEW, OnUpdateChatCommand)
END_MESSAGE_MAP()

CTheConnectorChatView::CTheConnectorChatView()
    : m_olderEntriesHidden(FALSE), m_job(NULL), m_pollTimer(0)
{
}
CTheConnectorChatView::~CTheConnectorChatView()
{
    ReleaseJob();
}
CTheConnectorChatDoc* CTheConnectorChatView::GetDocument()
{
    return (CTheConnectorChatDoc*)m_pDocument;
}
BOOL CTheConnectorChatView::PreCreateWindow(CREATESTRUCT& cs)
{
    cs.style |= WS_CLIPCHILDREN;
    return CView::PreCreateWindow(cs);
}

int CTheConnectorChatView::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CView::OnCreate(lpCreateStruct) == -1) return -1;
    CRect empty(0, 0, 0, 0);
    DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER;
    if (!m_endpointLabel.Create("Endpoint URL:", WS_CHILD | WS_VISIBLE, empty, this) ||
        !m_endpoint.Create(editStyle | ES_AUTOHSCROLL, empty, this, IDC_CHAT_ENDPOINT) ||
        !m_modelLabel.Create("Model ID:", WS_CHILD | WS_VISIBLE, empty, this) ||
        !m_model.Create(editStyle | ES_AUTOHSCROLL, empty, this, IDC_CHAT_MODEL) ||
        !m_historyLabel.Create("Conversation", WS_CHILD | WS_VISIBLE, empty, this) ||
        !m_history.Create(editStyle | ES_MULTILINE | ES_AUTOVSCROLL |
                          ES_READONLY | WS_VSCROLL, empty, this, IDC_CHAT_HISTORY) ||
        !m_messageLabel.Create("Message (Ctrl+Enter sends; Enter adds a line)",
                               WS_CHILD | WS_VISIBLE, empty, this) ||
        !m_message.Create(editStyle | ES_MULTILINE | ES_AUTOVSCROLL |
                          ES_WANTRETURN | WS_VSCROLL, empty, this, IDC_CHAT_MESSAGE) ||
        !m_send.Create("&Send", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                       BS_DEFPUSHBUTTON, empty, this, IDC_CHAT_SEND) ||
        !m_newChat.Create("&New chat", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                          BS_PUSHBUTTON, empty, this, IDC_CHAT_NEW) ||
        !m_status.Create("Ready. Choose an active Connector model ID.",
                         WS_CHILD | WS_VISIBLE | SS_NOPREFIX, empty, this))
        return -1;

    CFont* font = CFont::FromHandle((HFONT)::GetStockObject(DEFAULT_GUI_FONT));
    CWnd* control = GetWindow(GW_CHILD);
    while (control != NULL)
    {
        control->SetFont(font);
        control = control->GetNextWindow();
    }
    m_endpoint.SetLimitText(2048);
    m_model.SetLimitText(100);
    m_message.SetLimitText(4096);
    m_history.SetLimitText(CHAT_DISPLAY_LIMIT);
    m_endpoint.SetWindowText(AfxGetApp()->GetProfileString("Connection",
        "Endpoint", "http://10.0.2.2:8130/v1/chat/completions"));
    m_model.SetWindowText(AfxGetApp()->GetProfileString("Connection", "Model", "connector-demo"));
    return 0;
}

void CTheConnectorChatView::OnInitialUpdate()
{
    CView::OnInitialUpdate();
    GetParentFrame()->ShowWindow(SW_SHOWMAXIMIZED);
    CRect bounds;
    GetClientRect(&bounds);
    LayoutControls(bounds.Width(), bounds.Height());
    m_message.SetFocus();
}
void CTheConnectorChatView::OnDraw(CDC* pDC)
{
    CRect bounds;
    GetClientRect(&bounds);
    pDC->FillSolidRect(&bounds, ::GetSysColor(COLOR_BTNFACE));
}
void CTheConnectorChatView::LayoutControls(int width, int height)
{
    if (!m_endpoint.GetSafeHwnd()) return;
    const int margin = 8;
    int innerWidth = width - 2 * margin;
    if (innerWidth < 1) innerWidth = 1;
    int editWidth = innerWidth - 88;
    if (editWidth < 1) editWidth = 1;
    m_endpointLabel.MoveWindow(margin, 12, 84, 18);
    m_endpoint.MoveWindow(margin + 88, 8, editWidth, 23);
    m_modelLabel.MoveWindow(margin, 42, 84, 18);
    m_model.MoveWindow(margin + 88, 38, editWidth, 23);
    m_historyLabel.MoveWindow(margin, 68, innerWidth, 18);
    int messageTop = height - 126;
    if (messageTop < 132) messageTop = 132;
    m_history.MoveWindow(margin, 88, innerWidth, messageTop - 114);
    m_messageLabel.MoveWindow(margin, messageTop - 20, innerWidth, 18);
    int messageWidth = innerWidth - 92;
    if (messageWidth < 1) messageWidth = 1;
    m_message.MoveWindow(margin, messageTop, messageWidth, 88);
    m_send.MoveWindow(width - margin - 84, messageTop, 84, 27);
    m_newChat.MoveWindow(width - margin - 84, messageTop + 35, 84, 27);
    m_status.MoveWindow(margin, messageTop + 96, innerWidth, 20);
}
void CTheConnectorChatView::OnSize(UINT nType, int cx, int cy)
{
    CView::OnSize(nType, cx, cy);
    LayoutControls(cx, cy);
}
void CTheConnectorChatView::OnSetFocus(CWnd* pOldWnd)
{
    CView::OnSetFocus(pOldWnd);
    if (m_message.GetSafeHwnd()) m_message.SetFocus();
}
BOOL CTheConnectorChatView::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg->message == WM_KEYDOWN)
    {
        HWND focus = ::GetFocus();
        if (pMsg->wParam == VK_RETURN && focus == m_message.GetSafeHwnd() &&
            (::GetKeyState(VK_CONTROL) & 0x8000))
        {
            OnSend(); return TRUE;
        }
        if (pMsg->wParam == VK_TAB && ::IsChild(m_hWnd, focus))
        {
            CWnd* next = GetNextDlgTabItem(GetFocus(),
                (::GetKeyState(VK_SHIFT) & 0x8000) != 0);
            if (next != NULL) next->SetFocus();
            return TRUE;
        }
        if (pMsg->wParam == VK_RETURN && focus == m_send.GetSafeHwnd())
        {
            OnSend(); return TRUE;
        }
        if (pMsg->wParam == VK_RETURN && focus == m_newChat.GetSafeHwnd())
        {
            OnNewChat(); return TRUE;
        }
    }
    return CView::PreTranslateMessage(pMsg);
}
void CTheConnectorChatView::SetBusy(BOOL busy)
{
    m_send.EnableWindow(!busy);
    m_newChat.EnableWindow(!busy);
    m_endpoint.EnableWindow(!busy);
    m_model.EnableWindow(!busy);
    m_message.SetReadOnly(busy);
    m_send.SetWindowText(busy ? "Waiting..." : "&Send");
}
void CTheConnectorChatView::SaveConnection()
{
    if (!m_endpoint.GetSafeHwnd() || !m_model.GetSafeHwnd()) return;
    CString endpoint, model;
    m_endpoint.GetWindowText(endpoint);
    m_model.GetWindowText(model);
    AfxGetApp()->WriteProfileString("Connection", "Endpoint", endpoint);
    AfxGetApp()->WriteProfileString("Connection", "Model", model);
}
void CTheConnectorChatView::AppendEntry(LPCTSTR speaker, const CString& text)
{
    CString entry = CString(speaker) + ":\r\n";
    // The ANSI edit control requires CR/LF; preserve all other whitespace.
    for (int i = 0; i < text.GetLength(); ++i)
    {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) entry += '\r';
        entry += text[i];
    }
    entry += "\r\n\r\n";
    m_displayEntries.Add(entry);
    CString transcript;
    for (;;)
    {
        transcript = m_olderEntriesHidden ?
            "[Earlier screen text is hidden. Accepted messages remain in conversation context.]\r\n\r\n" : "";
        for (int j = 0; j < m_displayEntries.GetSize(); ++j) transcript += m_displayEntries[j];
        if (transcript.GetLength() <= CHAT_DISPLAY_LIMIT || m_displayEntries.GetSize() <= 1) break;
        m_displayEntries.RemoveAt(0);
        m_olderEntriesHidden = TRUE;
    }
    m_history.SetWindowText(transcript);
    m_history.SetSel(transcript.GetLength(), transcript.GetLength());
    m_history.SendMessage(EM_SCROLLCARET);
}

void CTheConnectorChatView::OnSend()
{
    if (m_job != NULL) return;
    CString text, endpoint, model;
    m_message.GetWindowText(text);
    m_endpoint.GetWindowText(endpoint);
    m_model.GetWindowText(model);
    endpoint.TrimLeft(); endpoint.TrimRight();
    model.TrimLeft(); model.TrimRight();
    CString nonblank = text;
    nonblank.TrimLeft(); nonblank.TrimRight();
    if (nonblank.IsEmpty())
    {
        m_status.SetWindowText("Type a message first."); m_message.SetFocus(); return;
    }
    if (endpoint.IsEmpty() || model.IsEmpty())
    {
        m_status.SetWindowText("Enter an endpoint URL and an active model ID."); return;
    }
    std::string textUtf8, modelUtf8;
    if (!ChatAnsiToUtf8(text, textUtf8) || !ChatAnsiToUtf8(model, modelUtf8))
    {
        m_status.SetWindowText("The message could not be converted to UTF-8."); return;
    }
    CHttpChatJob* job = NULL;
    CWinThread* thread = NULL;
    BOOL addedMessage = FALSE;
    BOOL workerReference = FALSE;
    try
    {
        m_messages.push_back(ChatMessage("user", textUtf8));
        addedMessage = TRUE;
        std::string body = BuildChatRequest(modelUtf8, m_messages);
        if (body.size() > CHAT_REQUEST_LIMIT)
        {
            m_messages.pop_back();
            addedMessage = FALSE;
            m_status.SetWindowText("Conversation is too large. Start a new chat."); return;
        }
        job = new CHttpChatJob;
        job->url = endpoint;
        job->body = body;
        m_pollTimer = SetTimer(1, 100, NULL);
        if (m_pollTimer != 0)
        {
            // The worker owns a reference independently of the view's lifetime.
            job->AddRef();
            workerReference = TRUE;
            thread = AfxBeginThread(CHttpChatJob::Run, job);
        }
    }
    catch (CException* exception)
    {
        exception->Delete();
    }
    catch (...)
    {
        // std::string/vector allocations may also fail on a small guest.
    }
    if (thread == NULL)
    {
        if (m_pollTimer != 0) KillTimer(m_pollTimer);
        m_pollTimer = 0;
        if (job != NULL)
        {
            if (workerReference) job->Release();
            job->Release();
        }
        if (addedMessage) m_messages.pop_back();
        m_status.SetWindowText("Unable to start the request. Check available memory."); return;
    }
    m_job = job;
    m_endpoint.SetWindowText(endpoint);
    m_model.SetWindowText(model);
    SaveConnection();
    AppendEntry("You", text);
    SetBusy(TRUE);
    m_status.SetWindowText("Waiting for The Connector...");
}

void CTheConnectorChatView::OnTimer(UINT nIDEvent)
{
    if (nIDEvent != m_pollTimer || m_job == NULL || !m_job->IsFinished())
    {
        CView::OnTimer(nIDEvent); return;
    }
    KillTimer(m_pollTimer); m_pollTimer = 0;
    CString reply;
    BOOL substituted = FALSE;
    if (m_job->success && !ChatUtf8ToAnsi(m_job->replyUtf8, reply, &substituted))
    {
        m_job->success = FALSE;
        m_job->error = "The reply could not be converted to the Windows character set.";
    }
    // Account for CR/LF expansion before passing text to a Win98 edit control.
    int displayLength = reply.GetLength();
    for (int i = 0; i < reply.GetLength(); ++i)
        if (reply[i] == '\n' && (i == 0 || reply[i - 1] != '\r')) ++displayLength;
    if (m_job->success && displayLength > CHAT_REPLY_LIMIT)
    {
        m_job->success = FALSE;
        m_job->error = "Reply is too large for the Windows 98 text control (28000 bytes).";
    }
    if (m_job->success)
    {
        m_messages.push_back(ChatMessage("assistant", m_job->replyUtf8));
        AppendEntry("AI", reply.IsEmpty() ? CString("[Empty reply]") : reply);
        m_message.SetWindowText("");
        m_status.SetWindowText(substituted ?
            "Reply received. Some characters were replaced for this Windows character set." :
            "Reply received.");
    }
    else
    {
        // A failed turn is not included in a later retry's conversation.
        if (!m_messages.empty()) m_messages.pop_back();
        CString error = m_job->error;
        if (error.GetLength() > 2000) error = error.Left(2000);
        AppendEntry("Error", error);
        m_status.SetWindowText("Request failed. Your message is kept for retry.");
    }
    ReleaseJob(); SetBusy(FALSE); m_message.SetFocus();
}
void CTheConnectorChatView::OnNewChat()
{
    if (m_job != NULL) return;
    m_messages.clear(); m_displayEntries.RemoveAll(); m_olderEntriesHidden = FALSE;
    m_history.SetWindowText(""); m_message.SetWindowText("");
    m_status.SetWindowText("New chat. Ready to send."); m_message.SetFocus();
}
void CTheConnectorChatView::OnUpdateChatCommand(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_job == NULL);
}
void CTheConnectorChatView::ReleaseJob()
{
    if (m_job != NULL) { m_job->Release(); m_job = NULL; }
}
void CTheConnectorChatView::OnDestroy()
{
    SaveConnection();
    if (m_pollTimer != 0) KillTimer(m_pollTimer);
    m_pollTimer = 0;
    ReleaseJob();
    CView::OnDestroy();
}
