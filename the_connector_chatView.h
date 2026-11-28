// A simple ANSI chat view for Visual C++ 6.0 / Windows 98.
#if !defined(AFX_THE_CONNECTOR_CHATVIEW_H__INCLUDED_)
#define AFX_THE_CONNECTOR_CHATVIEW_H__INCLUDED_

#include "ChatProtocol.h"
class CTheConnectorChatDoc;
class CHttpChatJob;

class CTheConnectorChatView : public CView
{
protected:
    CTheConnectorChatView();
    DECLARE_DYNCREATE(CTheConnectorChatView)
public:
    virtual ~CTheConnectorChatView();
    CTheConnectorChatDoc* GetDocument();
    virtual void OnDraw(CDC* pDC);
    virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
    virtual BOOL PreTranslateMessage(MSG* pMsg);
protected:
    virtual void OnInitialUpdate();
    void LayoutControls(int width, int height);
    void SetBusy(BOOL busy);
    void AppendEntry(LPCTSTR speaker, const CString& text);
    void ReleaseJob();
    void SaveConnection();
    CStatic m_endpointLabel;
    CEdit m_endpoint;
    CStatic m_modelLabel;
    CEdit m_model;
    CStatic m_historyLabel;
    CEdit m_history;
    CStatic m_messageLabel;
    CEdit m_message;
    CButton m_send;
    CButton m_newChat;
    CStatic m_status;
    CStringArray m_displayEntries;
    BOOL m_olderEntriesHidden;
    std::vector<ChatMessage> m_messages;
    CHttpChatJob* m_job;
    UINT m_pollTimer;
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnSetFocus(CWnd* pOldWnd);
    afx_msg void OnDestroy();
    afx_msg void OnTimer(UINT nIDEvent);
    afx_msg void OnSend();
    afx_msg void OnNewChat();
    afx_msg void OnUpdateChatCommand(CCmdUI* pCmdUI);
    DECLARE_MESSAGE_MAP()
};
#endif
