#include "TestFramework.h"
#include "ui/ChatBox.h"

// What the chat box does with a line the player sends.
using namespace mv;

MV_TEST("The chat box passes every staff command to the server, and keeps mistyped ones to itself")
{
    ChatBox chat;
    const auto sent = [&](const std::string& typed) {
        chat.Submit(typed);
        return chat.TakeSent().value_or("");
    };
    for (const std::string command : {"/staff", "/kick", "/suspend", "/ban", "/unban", "/record", "/weather", "/level", "/choosepath"})
        MV_CHECK(sent(command).starts_with(command));
    MV_CHECK(sent("/level 20") == "/level 20");
    MV_CHECK(sent("/Level 20") == "/level 20");
    MV_CHECK(sent("/levle 20").empty());
    MV_CHECK(sent("Hello") == "Hello");
}
