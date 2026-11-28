#if !defined(AFX_HTTPCHATCLIENT_H__INCLUDED_)
#define AFX_HTTPCHATCLIENT_H__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif

#include <afxwin.h>
#include <string>

// The Windows 98 interface uses the machine's ANSI code page. The bridge
// receives UTF-8 JSON. A successful reply conversion may replace characters
// which are unavailable in that ANSI code page; usedDefault reports this.
BOOL ChatAnsiToUtf8(const CString& text, std::string& utf8);
BOOL ChatUtf8ToAnsi(const std::string& utf8, CString& text,
                    BOOL* usedDefault = NULL);

// The UI owns the initial reference. Before AfxBeginThread, AddRef for the
// worker; release that reference if thread creation fails. The worker releases
// its own reference at completion. The UI may release its reference on close
// without waiting or leaving the worker with a pointer to a destroyed window.
class CHttpChatJob
{
public:
    CHttpChatJob();
    void AddRef();
    void Release();
    BOOL IsFinished();
    static UINT Run(LPVOID parameter);

    // Set these inputs before starting the worker; never mutate them afterward.
    CString url;
    std::string body;

    // Read these outputs only after IsFinished returns TRUE.
    std::string replyUtf8;
    CString error;
    BOOL success;
    volatile LONG finished;

private:
    virtual ~CHttpChatJob();
    CHttpChatJob(const CHttpChatJob&);
    CHttpChatJob& operator=(const CHttpChatJob&);
    volatile LONG m_references;
    void Execute();
};

#endif
