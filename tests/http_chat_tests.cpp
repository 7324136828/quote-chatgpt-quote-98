#include "../StdAfx.h"
#include "../HttpChatClient.h"
#include "../ChatProtocol.h"
#include <stdio.h>
#include <stdlib.h>

// Build this console test separately from the VC6 application. It exercises
// the actual WinINet client against the local Python fixture server.
static CWinApp testApplication;
static int checks = 0;

static void Check(BOOL condition, LPCSTR description)
{
    ++checks;
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(1);
    }
}

static CHttpChatJob* Request(const CString& url)
{
    CHttpChatJob* job = new CHttpChatJob;
    job->url = url;
    std::vector<ChatMessage> messages;
    messages.push_back(ChatMessage("user", "test \"message\"\n"));
    job->body = BuildChatRequest("connector-demo", messages);
    job->AddRef();
    CHttpChatJob::Run(job);
    Check(job->IsFinished(), "the worker publishes completion");
    return job;
}

static void Reject(const CString& url, LPCSTR expected)
{
    CHttpChatJob* job = Request(url);
    Check(!job->success, expected);
    Check(!job->error.IsEmpty(), "failed requests include a useful error");
    job->Release();
}

static void RejectWithError(const CString& url, LPCSTR fragment, LPCSTR expected)
{
    CHttpChatJob* job = Request(url);
    Check(!job->success && job->error.Find(fragment) != -1, expected);
    job->Release();
}

int main(int argc, char** argv)
{
    if (!AfxWinInit(GetModuleHandle(NULL), NULL, GetCommandLine(), 0))
        return 2;
    if (argc != 2)
    {
        fprintf(stderr, "Usage: http_chat_tests.exe http://127.0.0.1:port\n");
        return 2;
    }
    CString base = argv[1];
    CHttpChatJob* job = Request(base + "/ok?echo=1");
    if (!job->success)
        fprintf(stderr, "HTTP error: %s\n", (LPCSTR)job->error);
    Check(job->success, "HTTP POST reads a fragmented success reply");
    Check(job->replyUtf8 == "Plain text.\n<markup stays literal> \"quoted\" "
          "caf\xc3\xa9 \xe2\x98\x83",
          "reply text is decoded without adding formatting");
    job->Release();

    job = Request(base + "/chunked");
    Check(job->success && job->replyUtf8 == "chunked reply\nsecond line",
          "chunked response is read completely");
    job->Release();

    job = Request(base + "/error");
    Check(!job->success, "HTTP 400 fails");
    Check(job->error.Find("400") != -1 &&
          job->error.Find("Bridge says no") != -1,
          "HTTP errors include both status and bridge error text");
    job->Release();

    RejectWithError(base + "/redirect", "HTTP 302", "redirects are not followed");
    Reject(base + "/malformed", "malformed success JSON fails");
    RejectWithError(base + "/large", "1 MB", "large declared response is rejected");
    RejectWithError(base + "/large-stream", "1 MB", "large undeclared response is rejected");
    Reject(base + "/incomplete", "incomplete response is rejected");
    Reject("https://127.0.0.1/test", "HTTPS is rejected for Windows 98");
    Reject("http://user:password@127.0.0.1/test", "URL credentials are rejected");
    Reject("http://@127.0.0.1/test", "empty URL credentials are rejected");
    Reject(base + "/ok#fragment", "URL fragments are rejected");
    Reject(base + "/ok\r\nX-Test: bad", "URL newlines are rejected");
    Reject(base + "/%0d%0a", "encoded URL newlines are rejected");
    Reject("http://127.0.0.1:65536/test", "oversized port is rejected");
    Reject("http://127.0.0.1:12x/test", "nonnumeric port is rejected");

    std::string utf8;
    CString ansi;
    BOOL usedDefault = TRUE;
    Check(ChatAnsiToUtf8("ASCII\r\n\"text\"", utf8), "ANSI converts to UTF-8");
    Check(utf8 == "ASCII\r\n\"text\"", "ASCII request text stays exact");
    Check(ChatUtf8ToAnsi(utf8, ansi, &usedDefault), "UTF-8 converts to ANSI");
    Check(ansi == "ASCII\r\n\"text\"" && !usedDefault,
          "ASCII reply text stays exact with no substitution");
    Check(ChatAnsiToUtf8("", utf8) && utf8.empty(), "empty input converts");
    Check(ChatUtf8ToAnsi("", ansi, &usedDefault) && ansi.IsEmpty() && !usedDefault,
          "empty reply converts");
    if (GetACP() == 1252)
    {
        Check(ChatUtf8ToAnsi("caf\xc3\xa9", ansi, &usedDefault) && !usedDefault,
              "representable Unicode text converts without substitution");
        Check(ChatUtf8ToAnsi("\xe2\x98\x83", ansi, &usedDefault) && usedDefault,
              "unrepresentable Unicode text reports substitution");
    }

    // Model closing a view during an in-flight request. The suspended thread
    // owns a reference, and no UI/window survives or is notified by this job.
    job = new CHttpChatJob;
    job->url = base + "/ok?echo=1";
    std::vector<ChatMessage> messages;
    messages.push_back(ChatMessage("user", "test \"message\"\n"));
    job->body = BuildChatRequest("connector-demo", messages);
    job->AddRef();
    CWinThread* thread = AfxBeginThread(CHttpChatJob::Run, job,
        THREAD_PRIORITY_NORMAL, 0, CREATE_SUSPENDED);
    Check(thread != NULL, "background worker can be created");
    thread->m_bAutoDelete = FALSE;
    job->Release();
    thread->ResumeThread();
    Check(WaitForSingleObject(thread->m_hThread, 10000) == WAIT_OBJECT_0,
          "worker finishes after the view's reference has been dropped");
    delete thread;
    printf("Passed %d HTTP and encoding checks.\n", checks);
    return 0;
}
