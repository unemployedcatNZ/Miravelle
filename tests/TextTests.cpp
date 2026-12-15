#include "TestFramework.h"

#include "miravelle/shared/text/TextField.h"
#include "miravelle/shared/text/TextSearch.h"

using namespace mv;

MV_TEST("Search ignores case and matches every word")
{
    MV_CHECK(SearchScore("chapel", "Old Chapel") > 0);
    MV_CHECK(SearchScore("CHAP", "Old Chapel") > 0);
    MV_CHECK(SearchScore("old chap", "Old Chapel") > 0);
    MV_CHECK(SearchScore("old castle", "Old Chapel") == 0);
    MV_CHECK(SearchScore("", "Old Chapel") == 0);
    MV_CHECK(SearchScore("   ", "Old Chapel") == 0);
}

MV_TEST("Search ranks word starts above mid-word matches")
{
    const std::vector<std::string> items = {"Civil Hall", "Village", "Siege Camp"};
    const std::vector<int> ranked = SearchRank("vil", items);
    MV_CHECK(ranked.size() == 2);
    MV_CHECK(ranked[0] == 1); // Village (starts with "vil") before Civil Hall
    MV_CHECK(ranked[1] == 0);
}

MV_TEST("Search puts an exact match first")
{
    const std::vector<std::string> items = {"Market Square", "Market"};
    const std::vector<int> ranked = SearchRank("market", items);
    MV_CHECK(ranked.size() == 2);
    MV_CHECK(ranked[0] == 1);
}

MV_TEST("Text field inserts, moves and deletes")
{
    TextField field;
    field.Insert("hello world");
    MV_CHECK(field.Text() == "hello world");
    field.MoveWordLeft();
    MV_CHECK(field.Caret() == 6);
    field.Insert("big ");
    MV_CHECK(field.Text() == "hello big world");
    field.MoveEnd();
    MV_CHECK(field.BackspaceWord());
    MV_CHECK(field.Text() == "hello big ");
    field.MoveHome();
    MV_CHECK(field.Delete());
    MV_CHECK(field.Text() == "ello big ");
    MV_CHECK(!field.Backspace()); // nothing before the caret
}

MV_TEST("Text field handles UTF-8 and drops control characters")
{
    TextField field;
    field.Insert("caf\xC3\xA9"); // café
    MV_CHECK(field.Backspace());
    MV_CHECK(field.Text() == "caf");
    field.Insert("a\nb\tc");
    MV_CHECK(field.Text() == "cafabc");
    field.MoveLeft();
    field.MoveLeft();
    MV_CHECK(field.Caret() == 4);
}

MV_TEST("Text field respects its length limit")
{
    TextField field(5);
    field.Insert("abcdefgh");
    MV_CHECK(field.Text() == "abcde");
    MV_CHECK(!field.Insert("x"));
}
