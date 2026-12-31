#include "AccountTestHelpers.h"
#include "TestFramework.h"
#include "WorldServer.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/net/Transport.h"

#include <barrier>
#include <chrono>
#include <thread>

// Names, login messages and who is let in.
using namespace mv;
using namespace account_tests;

MV_TEST("Character names follow the rules")
{
    MV_CHECK(game::CheckCharacterName("Aldric").empty());
    MV_CHECK(game::CheckCharacterName("Mary-Jane").empty());
    MV_CHECK(game::CheckCharacterName("O'Brien").empty());
    MV_CHECK(game::CheckCharacterName("Grapes").empty());
    MV_CHECK(!game::CheckCharacterName("Al").empty());           // too short
    MV_CHECK(!game::CheckCharacterName("Abcdefghijklmnopq").empty()); // too long
    MV_CHECK(!game::CheckCharacterName("Bob2").empty());         // digits
    MV_CHECK(!game::CheckCharacterName("Bob  Smith").empty());   // doubled space
    MV_CHECK(!game::CheckCharacterName("-Bob").empty());
    MV_CHECK(!game::CheckCharacterName("Kylia").empty());        // someone in the story
    MV_CHECK(!game::CheckCharacterName("Admin").empty());
    MV_CHECK(game::TidyName("aldric the bold") == "Aldric The Bold");
    MV_CHECK(game::CheckEmail("someone@example.com").empty() && !game::CheckEmail("nope").empty());
    MV_CHECK(game::CheckPassword("long enough").empty() && !game::CheckPassword("short").empty());
    for (int bits = 0; bits < 128; ++bits) {
        const game::Appearance a = game::Appearance::Unpack(static_cast<std::uint8_t>(bits));
        MV_CHECK(a.skin >= 0 && a.skin < game::Appearance::kSkinTones && a.hair >= 0 && a.hair < game::Appearance::kHairColours);
    }
    const game::Appearance look{true, 3, 5};
    const game::Appearance back = game::Appearance::Unpack(look.Pack());
    MV_CHECK(back.female && back.skin == 3 && back.hair == 5);
}

MV_TEST("Login messages survive the trip")
{
    net::CharacterList list{true, "Hi", {{7, "Aldric", 5, 12}, {9, "Bryn", 0, 1}}};
    net::CharacterList out;
    MV_CHECK(net::Decode(net::Encode(list), out));
    MV_CHECK(out.ok && out.message == "Hi" && out.characters.size() == 2 && out.characters[0].name == "Aldric" && out.characters[0].level == 12);
    list.refreshFailed = true;
    MV_CHECK(!net::Decode(net::Encode(list), out)); // a failed read must never carry partial previews
    list.characters.clear();
    MV_CHECK(net::Decode(net::Encode(list), out) && out.ok && out.refreshFailed && out.characters.empty());
    list.ok = false;
    MV_CHECK(net::Decode(net::Encode(list), out) && !out.ok && out.refreshFailed);
    net::AccountRequest request{net::kProtocolVersion, true, "a@b.co", "secret password"};
    net::AccountRequest r2;
    MV_CHECK(net::Decode(net::Encode(request), r2) && r2.createAccount && r2.password == "secret password");
    net::EntityEnter enter;
    enter.name = "Charlie";
    enter.role = game::Role::Admin;
    net::EntityEnter e2;
    MV_CHECK(net::Decode(net::Encode(enter), e2) && e2.role == game::Role::Admin && e2.name == "Charlie");
    net::PlayTicket ticket{"abc", "127.0.0.1", 27500};
    net::PlayTicket t2;
    MV_CHECK(net::Decode(net::Encode(ticket), t2) && t2.ticket == "abc" && t2.port == 27500);
}

MV_TEST("A client refuses a server whose key has changed")
{
    net::NetServer server;
    MV_CHECK(server.Listen(27593, 4));
    net::PublicKey wrong = server.Key();
    wrong[0] ^= 1;
    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", 27593, wrong));
    std::vector<net::NetEvent> events, serverEvents;
    bool disconnected = false;
    for (int i = 0; i < 400 && !disconnected; ++i) {
        server.Poll(serverEvents);
        client.Poll(events);
        for (const auto& e : events) disconnected |= e.type == net::NetEvent::Type::Disconnected;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    MV_CHECK(disconnected && client.KeyMismatch() && !client.IsConnected());
}

MV_TEST("A server for real players turns guests away")
{
    ServerConfig config;
    config.port = 27594;
    WorldServer server(config, Flat(), Rules());
    MV_CHECK(server.Start());
    net::NetClient client;
    MV_CHECK(client.Connect("127.0.0.1", config.port));
    std::vector<net::NetEvent> received;
    MV_CHECK(Pump([&] { server.Tick(); }, client, received, [&] { return client.IsConnected(); }));
    client.Send(net::Channel::Reliable, net::Encode(net::Hello{.compatibility = server.Compatibility()}));
    MV_CHECK(Pump([&] { server.Tick(); }, client, received, [&] { return Last<net::Reject>(received, net::MessageType::Reject).has_value(); }));
    MV_CHECK(Last<net::Reject>(received, net::MessageType::Reject)->reason == net::RejectReason::LoginRequired);
}
