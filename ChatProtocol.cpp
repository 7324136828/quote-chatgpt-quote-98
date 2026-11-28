// Do not include StdAfx.h: this file is also built as a portable C++98 module.
#include "ChatProtocol.h"
#include <map>

namespace
{
    const unsigned long MAX_JSON_BYTES = 2UL * 1024UL * 1024UL;
    const unsigned long MAX_JSON_NODES = 16384UL;
    const int MAX_JSON_DEPTH = 32;

    enum JsonType
    {
        JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT
    };

    struct JsonNode
    {
        JsonType type;
        std::string text;
        std::vector<int> items;
        std::map<std::string, int> members;

        JsonNode() : type(JSON_NULL) {}
    };

    class JsonParser
    {
    public:
        JsonParser(const std::string& input) : m_input(input), m_pos(0) {}

        bool Parse()
        {
            if (m_input.size() > MAX_JSON_BYTES)
                return Fail("The JSON response exceeds the 2 MiB limit.");
            SkipSpace();
            int root;
            if (!ReadValue(root, 0))
                return false;
            SkipSpace();
            if (m_pos != m_input.size())
                return Fail("Unexpected text follows the JSON response.");
            return true;
        }

        const JsonNode& Node(int index) const { return m_nodes[index]; }
        const std::string& Error() const { return m_error; }

        int Member(int object, const char* name) const
        {
            if (object < 0 || Node(object).type != JSON_OBJECT)
                return -1;
            std::map<std::string, int>::const_iterator found =
                Node(object).members.find(name);
            return found == Node(object).members.end() ? -1 : found->second;
        }

    private:
        const std::string& m_input;
        std::string::size_type m_pos;
        std::vector<JsonNode> m_nodes;
        std::string m_error;

        bool Fail(const char* error)
        {
            m_error = error;
            return false;
        }

        void SkipSpace()
        {
            while (m_pos < m_input.size())
            {
                char ch = m_input[m_pos];
                if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n')
                    break;
                ++m_pos;
            }
        }

        bool Consume(char ch)
        {
            if (m_pos < m_input.size() && m_input[m_pos] == ch)
            {
                ++m_pos;
                return true;
            }
            return false;
        }

        bool ReadHex(unsigned long& code)
        {
            code = 0;
            int i;
            for (i = 0; i < 4; ++i)
            {
                if (m_pos == m_input.size())
                    return Fail("Incomplete Unicode escape in the JSON response.");
                unsigned char ch = (unsigned char)m_input[m_pos++];
                unsigned long digit;
                if (ch >= '0' && ch <= '9') digit = ch - '0';
                else if (ch >= 'a' && ch <= 'f') digit = ch - 'a' + 10;
                else if (ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
                else return Fail("Invalid Unicode escape in the JSON response.");
                code = code * 16 + digit;
            }
            return true;
        }

        void AppendUnicode(std::string& result, unsigned long code)
        {
            if (code <= 0x7FUL)
                result += (char)code;
            else if (code <= 0x7FFUL)
            {
                result += (char)(0xC0UL | (code >> 6));
                result += (char)(0x80UL | (code & 0x3FUL));
            }
            else if (code <= 0xFFFFUL)
            {
                result += (char)(0xE0UL | (code >> 12));
                result += (char)(0x80UL | ((code >> 6) & 0x3FUL));
                result += (char)(0x80UL | (code & 0x3FUL));
            }
            else
            {
                result += (char)(0xF0UL | (code >> 18));
                result += (char)(0x80UL | ((code >> 12) & 0x3FUL));
                result += (char)(0x80UL | ((code >> 6) & 0x3FUL));
                result += (char)(0x80UL | (code & 0x3FUL));
            }
        }

        bool ReadUtf8(std::string& result)
        {
            unsigned char first = (unsigned char)m_input[m_pos];
            unsigned long code;
            int count;
            unsigned long minimum;
            if (first >= 0xC2 && first <= 0xDF)
            { count = 2; code = first & 0x1F; minimum = 0x80UL; }
            else if (first >= 0xE0 && first <= 0xEF)
            { count = 3; code = first & 0x0F; minimum = 0x800UL; }
            else if (first >= 0xF0 && first <= 0xF4)
            { count = 4; code = first & 0x07; minimum = 0x10000UL; }
            else
                return Fail("Invalid UTF-8 in the JSON response.");
            if (m_input.size() - m_pos < (std::string::size_type)count)
                return Fail("Incomplete UTF-8 in the JSON response.");
            int i;
            for (i = 1; i < count; ++i)
            {
                unsigned char next = (unsigned char)m_input[m_pos + i];
                if ((next & 0xC0) != 0x80)
                    return Fail("Invalid UTF-8 in the JSON response.");
                code = (code << 6) | (next & 0x3F);
            }
            if (code < minimum || code > 0x10FFFFUL ||
                (code >= 0xD800UL && code <= 0xDFFFUL))
                return Fail("Invalid Unicode character in the JSON response.");
            result.append(m_input, m_pos, count);
            m_pos += count;
            return true;
        }

        bool ReadString(std::string& result)
        {
            result.erase();
            if (!Consume('"'))
                return Fail("Expected a quoted JSON string.");
            while (m_pos < m_input.size())
            {
                unsigned char ch = (unsigned char)m_input[m_pos];
                if (ch >= 0x80)
                {
                    if (!ReadUtf8(result)) return false;
                    continue;
                }
                ++m_pos;
                if (ch == '"') return true;
                if (ch < 0x20)
                    return Fail("Unescaped control character in the JSON response.");
                if (ch != '\\')
                {
                    result += (char)ch;
                    continue;
                }
                if (m_pos == m_input.size())
                    return Fail("Incomplete escape in the JSON response.");
                ch = (unsigned char)m_input[m_pos++];
                switch (ch)
                {
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                case 'u':
                    {
                        unsigned long code;
                        if (!ReadHex(code)) return false;
                        if (code >= 0xD800UL && code <= 0xDBFFUL)
                        {
                            if (!Consume('\\') || !Consume('u'))
                                return Fail("A Unicode high surrogate has no matching low surrogate.");
                            unsigned long low;
                            if (!ReadHex(low)) return false;
                            if (low < 0xDC00UL || low > 0xDFFFUL)
                                return Fail("Invalid Unicode surrogate pair in the JSON response.");
                            code = 0x10000UL + ((code - 0xD800UL) << 10) +
                                   (low - 0xDC00UL);
                        }
                        else if (code >= 0xDC00UL && code <= 0xDFFFUL)
                            return Fail("Unpaired Unicode low surrogate in the JSON response.");
                        AppendUnicode(result, code);
                    }
                    break;
                default: return Fail("Invalid escape in the JSON response.");
                }
            }
            return Fail("Unterminated string in the JSON response.");
        }

        bool ReadLiteral(const char* literal)
        {
            while (*literal)
            {
                if (m_pos == m_input.size() || m_input[m_pos++] != *literal++)
                    return Fail("Invalid literal in the JSON response.");
            }
            return true;
        }

        bool ReadNumber()
        {
            Consume('-');
            if (!Consume('0'))
            {
                if (m_pos == m_input.size() ||
                    m_input[m_pos] < '1' || m_input[m_pos] > '9')
                    return Fail("Invalid number in the JSON response.");
                do { ++m_pos; }
                while (m_pos < m_input.size() && m_input[m_pos] >= '0' &&
                       m_input[m_pos] <= '9');
            }
            if (Consume('.'))
            {
                std::string::size_type start = m_pos;
                while (m_pos < m_input.size() && m_input[m_pos] >= '0' &&
                       m_input[m_pos] <= '9') ++m_pos;
                if (start == m_pos)
                    return Fail("Missing fraction digits in a JSON number.");
            }
            if (Consume('e') || Consume('E'))
            {
                if (!Consume('+')) Consume('-');
                std::string::size_type start = m_pos;
                while (m_pos < m_input.size() && m_input[m_pos] >= '0' &&
                       m_input[m_pos] <= '9') ++m_pos;
                if (start == m_pos)
                    return Fail("Missing exponent digits in a JSON number.");
            }
            return true;
        }

        bool ReadValue(int& index, int depth)
        {
            if (depth > MAX_JSON_DEPTH)
                return Fail("The JSON response exceeds the nesting limit.");
            if (m_nodes.size() >= MAX_JSON_NODES)
                return Fail("The JSON response contains too many values.");
            SkipSpace();
            if (m_pos == m_input.size())
                return Fail("The JSON response ended before a value was complete.");
            index = (int)m_nodes.size();
            m_nodes.push_back(JsonNode());
            char ch = m_input[m_pos];
            if (ch == '"')
            {
                m_nodes[index].type = JSON_STRING;
                return ReadString(m_nodes[index].text);
            }
            if (ch == '[' || ch == '{')
            {
                bool object = ch == '{';
                m_nodes[index].type = object ? JSON_OBJECT : JSON_ARRAY;
                ++m_pos;
                SkipSpace();
                char close = object ? '}' : ']';
                if (Consume(close)) return true;
                for (;;)
                {
                    std::string key;
                    if (object)
                    {
                        if (!ReadString(key)) return false;
                        if (m_nodes[index].members.find(key) !=
                            m_nodes[index].members.end())
                            return Fail("Duplicate object member in the JSON response.");
                        SkipSpace();
                        if (!Consume(':'))
                            return Fail("Expected a colon after a JSON member name.");
                    }
                    int child;
                    if (!ReadValue(child, depth + 1)) return false;
                    if (object) m_nodes[index].members[key] = child;
                    else m_nodes[index].items.push_back(child);
                    SkipSpace();
                    if (Consume(close)) return true;
                    if (!Consume(','))
                        return Fail("Expected a comma or closing JSON bracket.");
                    SkipSpace();
                }
            }
            if (ch == 'n') return ReadLiteral("null");
            if (ch == 't' || ch == 'f')
            {
                m_nodes[index].type = JSON_BOOL;
                return ReadLiteral(ch == 't' ? "true" : "false");
            }
            if (ch == '-' || (ch >= '0' && ch <= '9'))
            {
                m_nodes[index].type = JSON_NUMBER;
                return ReadNumber();
            }
            return Fail("Unexpected character in the JSON response.");
        }
    };

    bool GetText(const JsonParser& parser, int index, std::string& text)
    {
        if (index < 0 || parser.Node(index).type != JSON_STRING)
            return false;
        text = parser.Node(index).text;
        return true;
    }

    bool HasNul(const std::string& text)
    {
        return text.find('\0') != std::string::npos;
    }

    std::string ServerError(const JsonParser& parser)
    {
        std::string error;
        int envelope = parser.Member(0, "error");
        if (!GetText(parser, parser.Member(envelope, "message"), error) ||
            error.empty())
        {
            if (!GetText(parser, envelope, error) || error.empty())
                GetText(parser, parser.Member(0, "detail"), error);
        }
        if (HasNul(error))
            return "The server error contains an invalid NUL character.";
        return error;
    }

    void AppendQuoted(std::string& result, const std::string& value)
    {
        const char* hex = "0123456789abcdef";
        result += '"';
        std::string::size_type i;
        for (i = 0; i < value.size(); ++i)
        {
            unsigned char ch = (unsigned char)value[i];
            switch (ch)
            {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (ch < 0x20)
                {
                    result += "\\u00";
                    result += hex[(ch >> 4) & 0x0F];
                    result += hex[ch & 0x0F];
                }
                else result += (char)ch;
            }
        }
        result += '"';
    }
}

ChatMessage::ChatMessage(const std::string& roleValue,
                         const std::string& contentValue)
    : role(roleValue), content(contentValue)
{
}

std::string BuildChatRequest(const std::string& model,
                            const std::vector<ChatMessage>& messages)
{
    std::string request = "{\"model\":";
    AppendQuoted(request, model);
    request += ",\"stream\":false,\"messages\":[";
    std::vector<ChatMessage>::size_type i;
    for (i = 0; i < messages.size(); ++i)
    {
        if (i != 0) request += ',';
        request += "{\"role\":";
        AppendQuoted(request, messages[i].role);
        request += ",\"content\":";
        AppendQuoted(request, messages[i].content);
        request += '}';
    }
    request += "]}";
    return request;
}

bool ParseChatReply(const std::string& responseUtf8,
                    std::string& replyUtf8, std::string& errorUtf8)
{
    replyUtf8.erase();
    errorUtf8.erase();
    JsonParser parser(responseUtf8);
    if (!parser.Parse())
    {
        errorUtf8 = parser.Error();
        return false;
    }
    if (parser.Node(0).type != JSON_OBJECT)
    {
        errorUtf8 = "Expected a JSON object containing choices[0].message.content.";
        return false;
    }
    errorUtf8 = ServerError(parser);
    if (!errorUtf8.empty()) return false;
    int envelope = parser.Member(0, "error");
    if (envelope >= 0 && parser.Node(envelope).type != JSON_NULL)
    {
        errorUtf8 = "The server reported an error without a text message.";
        return false;
    }
    int choices = parser.Member(0, "choices");
    if (choices < 0 || parser.Node(choices).type != JSON_ARRAY ||
        parser.Node(choices).items.empty())
    {
        errorUtf8 = "The response does not contain a choice in choices[0].";
        return false;
    }
    int choice = parser.Node(choices).items[0];
    int message = parser.Member(choice, "message");
    int content = parser.Member(message, "content");
    std::string refusal;
    GetText(parser, parser.Member(message, "refusal"), refusal);
    if (HasNul(refusal))
    {
        errorUtf8 = "The model refusal contains an invalid NUL character.";
        return false;
    }
    if (GetText(parser, content, replyUtf8))
    {
        if (HasNul(replyUtf8))
        {
            replyUtf8.erase();
            errorUtf8 = "The text reply contains an invalid NUL character.";
            return false;
        }
        if (!replyUtf8.empty() || refusal.empty()) return true;
    }
    if (!refusal.empty())
        errorUtf8 = "The model refused the request: " + refusal;
    else
    {
        std::string finishReason;
        GetText(parser, parser.Member(choice, "finish_reason"), finishReason);
        int tools = parser.Member(message, "tool_calls");
        if (finishReason == "content_filter")
            errorUtf8 = "The reply was blocked by the model's content filter.";
        else if (tools >= 0 && parser.Node(tools).type == JSON_ARRAY &&
                 !parser.Node(tools).items.empty())
            errorUtf8 = "The model returned a tool call instead of a text reply. This client supports text replies only.";
        else
            errorUtf8 = "The response does not contain a text reply in choices[0].message.content.";
    }
    replyUtf8.erase();
    return false;
}

std::string ExtractChatError(const std::string& responseUtf8)
{
    JsonParser parser(responseUtf8);
    if (!parser.Parse() || parser.Node(0).type != JSON_OBJECT)
        return std::string();
    return ServerError(parser);
}
