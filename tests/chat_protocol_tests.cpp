#include "../ChatProtocol.h"
#include <iostream>
#include <cstdlib>

static int checks = 0;

static void Check(bool condition, const char* description)
{
    ++checks;
    if (!condition)
    {
        std::cerr << "FAIL: " << description << std::endl;
        std::exit(1);
    }
}

static std::string Reply(const std::string& contentJson)
{
    return "{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":" +
           contentJson + "}}]}";
}

static void Reject(const std::string& document, const char* description)
{
    std::string reply = "old reply";
    std::string error;
    Check(!ParseChatReply(document, reply, error), description);
    Check(reply.empty(), "failed parsing clears the previous reply");
    Check(!error.empty(), "failed parsing explains the failure");
}

int main()
{
    std::vector<ChatMessage> history;
    history.push_back(ChatMessage("system", "Keep \"all\" text.\n"));
    history.push_back(ChatMessage("user", "C:\\folder\t<literal>"));
    history.push_back(ChatMessage("assistant", "prior reply"));
    history.push_back(ChatMessage("user", "second message"));
    Check(BuildChatRequest("connector-demo", history) ==
        "{\"model\":\"connector-demo\",\"stream\":false,\"messages\":["
        "{\"role\":\"system\",\"content\":\"Keep \\\"all\\\" text.\\n\"},"
        "{\"role\":\"user\",\"content\":\"C:\\\\folder\\t<literal>\"},"
        "{\"role\":\"assistant\",\"content\":\"prior reply\"},"
        "{\"role\":\"user\",\"content\":\"second message\"}]}",
        "request escapes fields and includes the entire conversation in order");
    history.clear();
    Check(BuildChatRequest("m\"\\\n", history) ==
          "{\"model\":\"m\\\"\\\\\\n\",\"stream\":false,\"messages\":[]}",
          "model identifiers are escaped");
    history.push_back(ChatMessage("user", std::string("\0\x01\b\f\r", 5)));
    Check(BuildChatRequest("m", history).find("\\u0000\\u0001\\b\\f\\r") !=
          std::string::npos, "all JSON control characters are escaped");
    const std::string utf8 = "caf\xC3\xA9 \xF0\x9F\x98\x80";
    history.clear();
    history.push_back(ChatMessage("user", utf8));
    Check(BuildChatRequest("m", history).find(utf8) != std::string::npos,
          "request keeps UTF-8 intact");

    std::string reply, error;
    Check(ParseChatReply(Reply("\"  **literal**\\n```c++\\n<hi>\\n```  \""), reply, error),
          "plain content can contain markdown and HTML");
    Check(reply == "  **literal**\n```c++\n<hi>\n```  " && error.empty(),
          "reply preserves whitespace, markdown, and literal HTML");
    Check(ParseChatReply(Reply("\"caf\\u00e9 \\uD83D\\uDE00\""), reply, error),
          "Unicode escapes and surrogate pairs decode");
    Check(reply == utf8, "Unicode escapes produce the expected UTF-8 bytes");
    Check(ParseChatReply(Reply("\"" + utf8 + "\""), reply, error) && reply == utf8,
          "raw UTF-8 is preserved");
    Check(ParseChatReply(Reply("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\""), reply, error) &&
          reply == "\"\\/\b\f\n\r\t", "every supported string escape decodes");
    Check(ParseChatReply(Reply("\"\""), reply, error) && reply.empty() && error.empty(),
          "a legitimate empty-string completion is accepted");
    Check(ParseChatReply(" \r\n{\"meta\":[null,true,false,-1.25e+9,{\"x\":0}],"
                        "\"choices\":[{\"message\":{\"content\":\"first\"}},"
                        "{\"message\":{\"content\":\"second\"}}]}\t", reply, error) &&
          reply == "first", "unrelated JSON values and later choices are validated but ignored");

    Reject("", "empty JSON is rejected");
    Reject("[]", "wrong root shape is rejected");
    Reject("{}", "missing choices are rejected");
    Reject("{\"choices\":[]}", "empty choices are rejected");
    Reject("{\"choices\":{}}", "non-array choices are rejected");
    Reject("{\"choices\":[null]}", "non-object first choice is rejected");
    Reject("{\"choices\":[{\"message\":{}}]}", "missing content is rejected");
    Reject(Reply("null"), "null content without refusal is rejected");
    Reject(Reply("[]"), "non-string content is rejected");
    Reject(Reply("\"ok\\u0000hidden\""), "embedded NUL cannot truncate displayed text");
    Reject(Reply("\"\\uD800\""), "unpaired high surrogate is rejected");
    Reject(Reply("\"\\uDC00\""), "unpaired low surrogate is rejected");
    Reject(Reply("\"\\uD800\\u0041\""), "invalid surrogate pair is rejected");
    Reject(Reply("\"\\u00xz\""), "invalid hex escape is rejected");
    Reject(Reply("\"\\x41\""), "unsupported string escape is rejected");
    Reject(Reply("\"raw\nnewline\""), "raw string control characters are rejected");
    Reject(Reply("\"\xC0\xAF\""), "overlong UTF-8 is rejected");
    Reject(Reply("\"\xED\xA0\x80\""), "UTF-8 encoded surrogate is rejected");
    Reject(Reply("\"\xF4\x90\x80\x80\""), "out-of-range UTF-8 is rejected");
    Reject(Reply("\"\xE2\x82\""), "truncated UTF-8 is rejected");
    Reject(Reply("\"hi\"") + " trailing", "trailing junk is rejected");
    Reject("{\"choices\":[{\"message\":{\"content\":\"ok\",\"content\":\"other\"}}]}",
           "duplicate object names cannot make reply extraction ambiguous");
    Reject("{\"choices\":[{\"message\":{\"content\":\"ok\"}},]}",
           "array trailing comma is rejected");
    Reject("{\"choices\":[],}", "object trailing comma is rejected");
    Reject("{\"n\":01,\"choices\":[]}", "leading zero in number is rejected");
    Reject("{\"n\":1.,\"choices\":[]}", "missing fraction is rejected");
    Reject("{\"n\":1e,\"choices\":[]}", "missing exponent is rejected");
    Reject("{\"n\":tru,\"choices\":[]}", "incomplete literal is rejected");
    Reject("{\"choices\":[{\"message\":{\"content\":\"unterminated",
           "truncated response is rejected");
    std::string deep(34, '[');
    deep += "0";
    deep += std::string(34, ']');
    Reject(deep, "excessive nesting is rejected");
    Reject(Reply("\"" + std::string(2 * 1024 * 1024, 'x') + "\""),
           "oversized JSON is rejected");
    std::string wide = "[";
    int i;
    for (i = 0; i < 16384; ++i)
    {
        if (i) wide += ',';
        wide += '0';
    }
    wide += ']';
    Reject(wide, "excessive JSON node count is rejected");

    Check(!ParseChatReply("{\"choices\":[{\"message\":{\"content\":null,"
                         "\"refusal\":\"Cannot answer.\"}}]}", reply, error) &&
          error.find("Cannot answer.") != std::string::npos, "refusal is explained");
    Check(!ParseChatReply("{\"choices\":[{\"message\":{\"content\":null},"
                         "\"finish_reason\":\"content_filter\"}]}", reply, error) &&
          error.find("content filter") != std::string::npos, "content filter is explained");
    Check(!ParseChatReply("{\"choices\":[{\"message\":{\"content\":null,"
                         "\"tool_calls\":[{\"id\":\"call1\"}]}}]}", reply, error) &&
          error.find("tool call") != std::string::npos, "unsupported tool-only reply is explained");
    const std::string apiError = "{\"error\":{\"message\":\"Model \\\"missing\\\" not found.\","
                                 "\"type\":\"invalid_request_error\"}}";
    Check(ExtractChatError(apiError) == "Model \"missing\" not found.",
          "OpenAI error.message is extracted");
    Check(!ParseChatReply(apiError, reply, error) && error == ExtractChatError(apiError),
          "error envelopes on successful HTTP responses are still surfaced");
    Check(ExtractChatError("{\"detail\":\"Upstream unavailable.\"}") == "Upstream unavailable.",
          "FastAPI detail string is extracted");
    Check(ExtractChatError("{\"error\":\"simple error\"}") == "simple error",
          "simple JSON error string is extracted");
    Check(ExtractChatError("<html>failure</html>").empty(),
          "non-JSON HTTP errors fall back to the caller's HTTP status");
    Check(ExtractChatError("{\"detail\":\"truncated\\u0000hidden\"}").find("NUL") !=
          std::string::npos, "NUL in server errors cannot truncate displayed text");
    Check(ParseChatReply(Reply("\"recovered\""), reply, error) && error.empty(),
          "successful parse clears stale errors");
    std::cout << checks << " protocol checks passed." << std::endl;
    return 0;
}
