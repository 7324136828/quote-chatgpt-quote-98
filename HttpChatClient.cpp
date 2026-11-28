#include "StdAfx.h"
#include "HttpChatClient.h"
#include "ChatProtocol.h"
#include <wininet.h>
#include <vector>
#include <new>
#include <limits.h>

#pragma comment(lib, "wininet.lib")

#ifndef CP_UTF8
#define CP_UTF8 65001
#endif

#ifdef _UNICODE
#error This Windows 98 project must be built using the ANSI _MBCS configuration.
#endif

namespace
{
    const DWORD CHAT_MAX_RESPONSE = 1024UL * 1024UL;
    const int CHAT_MAX_URL = 4096;

    class CInternetHandle
    {
    public:
        CInternetHandle(HINTERNET handle) : m_handle(handle) {}
        ~CInternetHandle()
        {
            if (m_handle != NULL)
                InternetCloseHandle(m_handle);
        }
        HINTERNET Get() const { return m_handle; }
    private:
        CInternetHandle(const CInternetHandle&);
        CInternetHandle& operator=(const CInternetHandle&);
        HINTERNET m_handle;
    };

    void SetErrorWithoutThrow(CString& error, LPCSTR message)
    {
        try
        {
            error = message;
        }
        catch (CException* exception)
        {
            exception->Delete();
        }
        catch (...)
        {
            // The constructor provides a fallback message in case memory
            // cannot be allocated while reporting an exception.
        }
    }

    void SetInternetError(CString& error, LPCSTR operation, DWORD code)
    {
        char description[512];
        description[0] = '\0';
        DWORD count = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, description,
            sizeof(description), NULL);
        if (count == 0)
        {
            HMODULE module = GetModuleHandleA("wininet.dll");
            if (module != NULL)
                count = FormatMessageA(FORMAT_MESSAGE_FROM_HMODULE |
                    FORMAT_MESSAGE_IGNORE_INSERTS, module, code, 0,
                    description, sizeof(description), NULL);
        }
        while (count != 0 && (description[count - 1] == '\r' ||
                              description[count - 1] == '\n'))
            description[--count] = '\0';

        if (code == ERROR_INTERNET_TIMEOUT)
            error.Format("%s timed out. Please check the bridge and try again.",
                         operation);
        else if (code == ERROR_INTERNET_CANNOT_CONNECT)
            error.Format("%s failed: cannot connect to the bridge. Check the "
                         "endpoint, port, and host firewall (error %lu).",
                         operation, code);
        else if (code == ERROR_INTERNET_NAME_NOT_RESOLVED)
            error.Format("%s failed: the endpoint host could not be found "
                         "(error %lu).", operation, code);
        else
            error.Format("%s failed (WinINet error %lu). %s", operation, code,
                         description);
    }

    BOOL SetTimeouts(HINTERNET handle, CString& error)
    {
        DWORD connectTimeout = 15000UL;
        DWORD requestTimeout = 120000UL;
        if (!InternetSetOptionA(handle, INTERNET_OPTION_CONNECT_TIMEOUT,
                               &connectTimeout, sizeof(connectTimeout)) ||
            !InternetSetOptionA(handle, INTERNET_OPTION_SEND_TIMEOUT,
                               &requestTimeout, sizeof(requestTimeout)) ||
            !InternetSetOptionA(handle, INTERNET_OPTION_RECEIVE_TIMEOUT,
                               &requestTimeout, sizeof(requestTimeout)))
        {
            SetInternetError(error, "Setting HTTP timeouts", GetLastError());
            return FALSE;
        }
        return TRUE;
    }

    BOOL CrackEndpoint(const CString& url, CString& host, CString& object,
                       INTERNET_PORT& port, CString& error)
    {
        if (url.GetLength() == 0 || url.GetLength() > CHAT_MAX_URL)
        {
            error = "Enter an HTTP endpoint URL of at most 4096 characters.";
            return FALSE;
        }
        if (url.Left(7).CompareNoCase("http://") != 0)
        {
            error = "Use an http:// URL for the host Connector bridge. "
                    "Windows 98 does not provide the TLS needed by modern AI services.";
            return FALSE;
        }
        LPCSTR raw = (LPCSTR)url;
        int index;
        for (index = 0; index < url.GetLength(); ++index)
        {
            unsigned char value = (unsigned char)raw[index];
            if (value <= 32 || value >= 127 || value == '#' || value == '\\')
            {
                error = "The endpoint must be an ASCII URL without spaces, "
                        "control characters, backslashes, or a fragment. "
                        "Percent-encode non-ASCII path characters.";
                return FALSE;
            }
            if (value == '%' && index + 2 < url.GetLength() &&
                raw[index + 1] == '0' &&
                (raw[index + 2] == '0' || raw[index + 2] == 'a' ||
                 raw[index + 2] == 'A' || raw[index + 2] == 'd' ||
                 raw[index + 2] == 'D'))
            {
                error = "The endpoint cannot contain encoded NUL or newline characters.";
                return FALSE;
            }
        }

        char scheme[16];
        char hostBuffer[256];
        char username[CHAT_MAX_URL + 1];
        char password[CHAT_MAX_URL + 1];
        char path[CHAT_MAX_URL + 1];
        char extra[CHAT_MAX_URL + 1];
        URL_COMPONENTSA parts;
        ZeroMemory(&parts, sizeof(parts));
        parts.dwStructSize = sizeof(parts);
        parts.lpszScheme = scheme;
        parts.dwSchemeLength = sizeof(scheme);
        parts.lpszHostName = hostBuffer;
        parts.dwHostNameLength = sizeof(hostBuffer);
        parts.lpszUserName = username;
        parts.dwUserNameLength = sizeof(username);
        parts.lpszPassword = password;
        parts.dwPasswordLength = sizeof(password);
        parts.lpszUrlPath = path;
        parts.dwUrlPathLength = sizeof(path);
        parts.lpszExtraInfo = extra;
        parts.dwExtraInfoLength = sizeof(extra);
        if (!InternetCrackUrlA(raw, (DWORD)url.GetLength(), 0, &parts))
        {
            error = "The endpoint URL could not be parsed. Use "
                    "http://host:port/path with no embedded credentials.";
            return FALSE;
        }
        if (parts.nScheme != INTERNET_SCHEME_HTTP ||
            parts.dwHostNameLength == 0 || parts.nPort == 0)
        {
            error = "The endpoint must include an HTTP host and a valid port.";
            return FALSE;
        }
        // Also reject an empty user-info segment (http://@host/path).
        int authorityEnd = url.Find('/', 7);
        int queryStart = url.Find('?', 7);
        if (authorityEnd == -1 || (queryStart != -1 && queryStart < authorityEnd))
            authorityEnd = queryStart;
        if (authorityEnd == -1)
            authorityEnd = url.GetLength();
        if (parts.dwUserNameLength != 0 || parts.dwPasswordLength != 0 ||
            url.Mid(7, authorityEnd - 7).Find('@') != -1)
        {
            error = "Do not put usernames or passwords in the endpoint URL.";
            return FALSE;
        }
        CString authority = url.Mid(7, authorityEnd - 7);
        int portStart = authority.Find(':');
        if (portStart != -1)
        {
            // INTERNET_PORT is only 16 bits. Validate the original digits so
            // an oversized port cannot be silently truncated by an old DLL.
            CString portText = authority.Mid(portStart + 1);
            unsigned long numericPort = 0;
            if (portText.IsEmpty() || portText.GetLength() > 5)
            {
                error = "The endpoint port must be a number from 1 to 65535.";
                return FALSE;
            }
            for (index = 0; index < portText.GetLength(); ++index)
            {
                char digit = portText[index];
                if (digit < '0' || digit > '9')
                {
                    error = "The endpoint port must be a number from 1 to 65535. "
                            "Use an IPv4 address or a host name for Windows 98.";
                    return FALSE;
                }
                numericPort = numericPort * 10 + (digit - '0');
            }
            if (numericPort == 0 || numericPort > 65535UL)
            {
                error = "The endpoint port must be a number from 1 to 65535.";
                return FALSE;
            }
        }
        host = CString(hostBuffer, (int)parts.dwHostNameLength);
        object = parts.dwUrlPathLength == 0 ? CString("/") :
                 CString(path, (int)parts.dwUrlPathLength);
        if (parts.dwExtraInfoLength != 0)
            object += CString(extra, (int)parts.dwExtraInfoLength);
        port = parts.nPort;
        return TRUE;
    }
}

static BOOL ConvertAnsiToUtf8(const CString& text, std::string& utf8)
{
    utf8.erase();
    if (text.GetLength() == 0)
        return TRUE;
    int count = MultiByteToWideChar(CP_ACP, 0, (LPCSTR)text,
                                   text.GetLength(), NULL, 0);
    if (count == 0)
        return FALSE;
    std::vector<WCHAR> wide(count);
    if (MultiByteToWideChar(CP_ACP, 0, (LPCSTR)text, text.GetLength(),
                            &wide[0], count) != count)
        return FALSE;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, &wide[0], count,
                                   NULL, 0, NULL, NULL);
    if (bytes == 0)
        return FALSE;
    std::vector<char> converted(bytes);
    if (WideCharToMultiByte(CP_UTF8, 0, &wide[0], count, &converted[0],
                            bytes, NULL, NULL) != bytes)
        return FALSE;
    utf8.assign(&converted[0], bytes);
    return TRUE;
}

static BOOL ConvertUtf8ToAnsi(const std::string& utf8, CString& text, BOOL* usedDefault)
{
    text.Empty();
    if (usedDefault != NULL)
        *usedDefault = FALSE;
    if (utf8.empty())
        return TRUE;
    if (utf8.size() > INT_MAX)
        return FALSE;
    int count = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                   (int)utf8.size(), NULL, 0);
    if (count == 0)
        return FALSE;
    std::vector<WCHAR> wide(count);
    if (MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(),
                            &wide[0], count) != count)
        return FALSE;
    BOOL replaced = FALSE;
    int bytes = WideCharToMultiByte(CP_ACP, 0, &wide[0], count,
                                   NULL, 0, NULL, &replaced);
    if (bytes == 0)
        return FALSE;
    std::vector<char> converted(bytes);
    replaced = FALSE;
    if (WideCharToMultiByte(CP_ACP, 0, &wide[0], count, &converted[0],
                            bytes, NULL, &replaced) != bytes)
        return FALSE;
    text = CString(&converted[0], bytes);
    if (usedDefault != NULL)
    {
        // With flags 0 an old ANSI code page can also use a best-fit mapping,
        // which is not reported by lpUsedDefaultChar. Check the round trip to
        // report those text changes without requiring newer Windows flags.
        int roundTripCount = MultiByteToWideChar(CP_ACP, 0, &converted[0],
                                                bytes, NULL, 0);
        if (roundTripCount != count)
            replaced = TRUE;
        else
        {
            std::vector<WCHAR> roundTrip(roundTripCount);
            if (MultiByteToWideChar(CP_ACP, 0, &converted[0], bytes,
                                    &roundTrip[0], roundTripCount) != count)
                replaced = TRUE;
            else
                for (int index = 0; index < count; ++index)
                    if (wide[index] != roundTrip[index])
                    {
                        replaced = TRUE;
                        break;
                    }
        }
        *usedDefault = replaced;
    }
    return TRUE;
}

BOOL ChatAnsiToUtf8(const CString& text, std::string& utf8)
{
    try
    {
        return ConvertAnsiToUtf8(text, utf8);
    }
    catch (CException* exception)
    {
        exception->Delete();
    }
    catch (...)
    {
    }
    utf8.erase();
    return FALSE;
}

BOOL ChatUtf8ToAnsi(const std::string& utf8, CString& text, BOOL* usedDefault)
{
    try
    {
        return ConvertUtf8ToAnsi(utf8, text, usedDefault);
    }
    catch (CException* exception)
    {
        exception->Delete();
    }
    catch (...)
    {
    }
    text.Empty();
    if (usedDefault != NULL)
        *usedDefault = FALSE;
    return FALSE;
}

CHttpChatJob::CHttpChatJob()
    : error("The HTTP request could not be completed."), success(FALSE),
      finished(0), m_references(1)
{
}

CHttpChatJob::~CHttpChatJob()
{
}

void CHttpChatJob::AddRef()
{
    InterlockedIncrement((LONG*)&m_references);
}

void CHttpChatJob::Release()
{
    if (InterlockedDecrement((LONG*)&m_references) == 0)
        delete this;
}

BOOL CHttpChatJob::IsFinished()
{
    // ExchangeAdd has the same LONG signature in the VC6 SDK. This interlocked
    // read also makes the worker's output visible before the UI consumes it.
    return InterlockedExchangeAdd((LONG*)&finished, 0) != 0;
}

UINT CHttpChatJob::Run(LPVOID parameter)
{
    CHttpChatJob* job = (CHttpChatJob*)parameter;
    if (job == NULL)
        return 1;
    try
    {
        job->Execute();
    }
    catch (CException* exception)
    {
        exception->Delete();
        job->success = FALSE;
        SetErrorWithoutThrow(job->error, "The request could not be completed "
                            "because an MFC operation failed.");
    }
    catch (const std::bad_alloc&)
    {
        job->success = FALSE;
        SetErrorWithoutThrow(job->error, "There is not enough memory to complete "
                            "the HTTP request.");
    }
    catch (...)
    {
        job->success = FALSE;
        SetErrorWithoutThrow(job->error, "The HTTP request could not be completed.");
    }
    InterlockedExchange((LONG*)&job->finished, 1);
    job->Release();
    return 0;
}

void CHttpChatJob::Execute()
{
    CString host;
    CString object;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTP_PORT;
    if (!CrackEndpoint(url, host, object, port, error))
        return;
    if (body.empty() || body.size() > CHAT_MAX_RESPONSE)
    {
        error = "The JSON request must contain between 1 byte and 1 MB.";
        return;
    }

    CInternetHandle session(InternetOpenA("the_connector_chat/1.0",
        INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0));
    if (session.Get() == NULL)
    {
        SetInternetError(error, "Opening WinINet", GetLastError());
        return;
    }
    if (!SetTimeouts(session.Get(), error))
        return;
    CInternetHandle connection(InternetConnectA(session.Get(), (LPCSTR)host,
        port, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0));
    if (connection.Get() == NULL)
    {
        SetInternetError(error, "Connecting to the bridge", GetLastError());
        return;
    }
    LPCSTR acceptTypes[] = { "application/json", NULL };
    DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE |
                  INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_COOKIES |
                  INTERNET_FLAG_NO_AUTH | INTERNET_FLAG_NO_UI |
                  INTERNET_FLAG_NO_AUTO_REDIRECT;
    CInternetHandle request(HttpOpenRequestA(connection.Get(), "POST",
        (LPCSTR)object, "HTTP/1.0", NULL, acceptTypes, flags, 0));
    if (request.Get() == NULL)
    {
        SetInternetError(error, "Creating the HTTP request", GetLastError());
        return;
    }
    if (!SetTimeouts(request.Get(), error))
        return;
    const char headers[] = "Content-Type: application/json; charset=utf-8\r\n"
                           "Accept: application/json\r\n"
                           "Accept-Encoding: identity\r\n";
    if (!HttpSendRequestA(request.Get(), headers, sizeof(headers) - 1,
                          (LPVOID)body.c_str(), (DWORD)body.size()))
    {
        SetInternetError(error, "Sending the chat request", GetLastError());
        return;
    }
    DWORD status = 0;
    DWORD statusLength = sizeof(status);
    if (!HttpQueryInfoA(request.Get(), HTTP_QUERY_STATUS_CODE |
                        HTTP_QUERY_FLAG_NUMBER, &status, &statusLength, NULL))
    {
        SetInternetError(error, "Reading the HTTP status", GetLastError());
        return;
    }
    DWORD contentLength = 0;
    DWORD lengthSize = sizeof(contentLength);
    BOOL hasContentLength = HttpQueryInfoA(request.Get(),
        HTTP_QUERY_CONTENT_LENGTH | HTTP_QUERY_FLAG_NUMBER,
        &contentLength, &lengthSize, NULL);
    if (hasContentLength && contentLength > CHAT_MAX_RESPONSE)
    {
        error = "The bridge response exceeds the 1 MB limit.";
        return;
    }

    std::string response;
    char buffer[4096];
    for (;;)
    {
        DWORD bytesRead = 0;
        if (!InternetReadFile(request.Get(), buffer, sizeof(buffer), &bytesRead))
        {
            SetInternetError(error, "Reading the chat response", GetLastError());
            return;
        }
        if (bytesRead == 0)
            break;
        if (response.size() > CHAT_MAX_RESPONSE - bytesRead)
        {
            error = "The bridge response exceeds the 1 MB limit.";
            return;
        }
        response.append(buffer, bytesRead);
    }
    if (hasContentLength && response.size() != contentLength)
    {
        error = "The bridge response ended before its declared content length "
                "was received. Please try again.";
        return;
    }
    if (status < 200 || status >= 300)
    {
        CString detail;
        std::string detailUtf8 = ExtractChatError(response);
        if (!detailUtf8.empty())
            ChatUtf8ToAnsi(detailUtf8, detail);
        error.Format("The bridge returned HTTP %lu.%s%s", status,
                     detail.IsEmpty() ? "" : " ", (LPCSTR)detail);
        if (status >= 300 && status < 400)
            error += " Redirects are not followed; set the final endpoint URL.";
        return;
    }
    std::string parseError;
    if (!ParseChatReply(response, replyUtf8, parseError))
    {
        CString detail;
        ChatUtf8ToAnsi(parseError, detail);
        error = detail.IsEmpty() ? "The bridge did not return a valid chat reply." :
                                  detail;
        return;
    }
    error.Empty();
    success = TRUE;
}
