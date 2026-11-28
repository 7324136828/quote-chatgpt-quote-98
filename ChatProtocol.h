#if !defined(CHAT_PROTOCOL_H_INCLUDED)
#define CHAT_PROTOCOL_H_INCLUDED

#include <string>
#include <vector>

// Strings at this boundary contain UTF-8, independent of the Windows code page.
// This module intentionally uses only the C++98 library available in VC++ 6.0.
struct ChatMessage
{
    std::string role;
    std::string content;

    ChatMessage(const std::string& roleValue, const std::string& contentValue);
};

std::string BuildChatRequest(const std::string& model,
                            const std::vector<ChatMessage>& messages);
bool ParseChatReply(const std::string& responseUtf8,
                    std::string& replyUtf8, std::string& errorUtf8);
std::string ExtractChatError(const std::string& responseUtf8);

#endif
