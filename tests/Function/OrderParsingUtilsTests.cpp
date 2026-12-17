#include <catch2/catch_test_macros.hpp>
#include "Function/OrderParsingUtils.hpp"

struct GiveParserFixture {
  OrderParsingUtils::WarningGiveTakeOrder parsed;
};

struct TransportParserFixture {
  OrderParsingUtils::TransportOrder parsed;
};

TEST_CASE("TEACH parsing distinguishes existing and NEW students")
{
  std::vector<std::pair<int, bool>> students;
  const std::vector<std::pair<int, bool>> expected { { 10, false }, { 7, true }, { 8, false } };

  REQUIRE(OrderParsingUtils::tryParseTeachOrder(L"@TEACH 10 new 7 8", students));
  CHECK(students == expected);
}

TEST_CASE("TEACH parsing rejects a NEW reference without a number")
{
  std::vector<std::pair<int, bool>> students;

  CHECK_FALSE(OrderParsingUtils::tryParseTeachOrder(L"TEACH NEW", students));
  CHECK(students.empty());
}

TEST_CASE("Rename order is appended to the origin unit outside FORM blocks")
{
  std::vector<std::wstring> orders { L"FORM 1", L"NAME UNIT \"Child\"", L"END" };
  const std::vector<std::wstring> expected {
    L"FORM 1", L"NAME UNIT \"Child\"", L"END", L"NAME UNIT \"New name\""
  };

  REQUIRE(OrderParsingUtils::appendNameUnitOrder(orders, 0, L"New name"));
  CHECK(orders == expected);
}

TEST_CASE("Rename order is inserted into the requested FORM block")
{
  std::vector<std::wstring> orders { L"FORM 1", L"END", L"FORM 2", L"WORK", L"END" };
  const std::vector<std::wstring> expected {
    L"FORM 1", L"END", L"FORM 2", L"WORK", L"NAME UNIT \"Second\"", L"END"
  };

  REQUIRE(OrderParsingUtils::appendNameUnitOrder(orders, 2, L"Second"));
  CHECK(orders == expected);
}

TEST_CASE("Rename order quotes and escapes the entered name")
{
  std::vector<std::wstring> orders;
  const std::wstring name = L"The \"Guard\"\\North; home";

  REQUIRE(OrderParsingUtils::appendNameUnitOrder(orders, 0, name));
  std::vector<std::wstring> tokens;
  std::vector<bool> quoted;
  REQUIRE(OrderParsingUtils::tokenizeOrderLine(orders.front(), tokens, quoted));
  REQUIRE(tokens.size() == 3);
  const std::wstring parsedName = tokens[2];
  CHECK(parsedName == name);
}

TEST_CASE("Rename order rejects an empty name without changing orders")
{
  std::vector<std::wstring> orders { L"WORK" };
  const std::vector<std::wstring> expected = orders;

  CHECK_FALSE(OrderParsingUtils::appendNameUnitOrder(orders, 0, L"  "));
  CHECK(orders == expected);
}

TEST_CASE("Rename order rejects a missing FORM block without changing orders")
{
  std::vector<std::wstring> orders { L"FORM 1", L"END" };
  const std::vector<std::wstring> expected = orders;

  CHECK_FALSE(OrderParsingUtils::appendNameUnitOrder(orders, 2, L"Name"));
  CHECK(orders == expected);
}

TEST_CASE("Rename order rejects a multiline name without changing orders")
{
  std::vector<std::wstring> orders { L"WORK" };
  const std::vector<std::wstring> expected = orders;

  CHECK_FALSE(OrderParsingUtils::appendNameUnitOrder(orders, 0, L"Name\nWORK"));
  CHECK(orders == expected);
}

TEST_CASE("Rename order rejects an unfinished FORM block without changing orders")
{
  std::vector<std::wstring> orders { L"FORM 1", L"WORK" };
  const std::vector<std::wstring> expected = orders;

  CHECK_FALSE(OrderParsingUtils::appendNameUnitOrder(orders, 0, L"Name"));
  CHECK(orders == expected);
}

TEST_CASE("OrderParsingUtils parses COMBAT skill command")
{
  std::wstring skillOperand;
  REQUIRE(OrderParsingUtils::tryParseCombatOrder(L"COMBAT fire", skillOperand));
  CHECK(skillOperand == L"fire");
}

TEST_CASE("OrderParsingUtils parses repeated COMBAT skill command")
{
  std::wstring skillOperand;
  REQUIRE(OrderParsingUtils::tryParseCombatOrder(L"@combat fire", skillOperand));
  CHECK(skillOperand == L"fire");
}

TEST_CASE("OrderParsingUtils reports COMBAT command with missing or extra operands")
{
  std::wstring skillOperand;
  REQUIRE(OrderParsingUtils::tryParseCombatOrder(L"COMBAT", skillOperand));
  CHECK(skillOperand.empty());
  REQUIRE(OrderParsingUtils::tryParseCombatOrder(L"COMBAT FIRE EXTRA", skillOperand));
  CHECK(skillOperand.empty());
}

TEST_CASE("OrderParsingUtils does not parse a different command as COMBAT")
{
  std::wstring skillOperand;
  CHECK_FALSE(OrderParsingUtils::tryParseCombatOrder(L"@STUDY FIRE", skillOperand));
}

TEST_CASE("OrderParsingUtils applies unit flag orders and supports repeat markers")
{
  UnitFlags flags;
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"@AVOID 1", flags));
  CHECK(flags.avoid);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"GUARD yes", flags));
  CHECK(flags.guard);
  CHECK_FALSE(flags.avoid);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"BEHIND on", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"HOLD 0", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"NOAID true", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"NOCROSS off", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SHARE 1", flags));
  CHECK(flags.behind);
  CHECK_FALSE(flags.hold);
  CHECK(flags.noaid);
  CHECK_FALSE(flags.nocross);
  CHECK(flags.share);
}

TEST_CASE("OrderParsingUtils applies reveal, consume, and spoils resets")
{
  UnitFlags flags;
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"REVEAL FACTION", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"CONSUME UNIT", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS FLY", flags));
  CHECK(flags.reveal == UnitFlags::Reveal::Faction);
  CHECK(flags.consume == UnitFlags::Consume::Unit);
  CHECK(flags.spoils == UnitFlags::Spoils::Fly);

  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"CONSUME FACTION", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS WALK", flags));
  CHECK(flags.consume == UnitFlags::Consume::Faction);
  CHECK(flags.spoils == UnitFlags::Spoils::Walk);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS RIDE", flags));
  CHECK(flags.spoils == UnitFlags::Spoils::Ride);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS SWIM", flags));
  CHECK(flags.spoils == UnitFlags::Spoils::Swim);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS SAIL", flags));
  CHECK(flags.spoils == UnitFlags::Spoils::Sail);
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS ALL", flags));
  CHECK(flags.spoils == UnitFlags::Spoils::All);

  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"REVEAL", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"CONSUME", flags));
  REQUIRE(OrderParsingUtils::applyUnitFlagOrder(L"SPOILS", flags));
  CHECK(flags.reveal == UnitFlags::Reveal::NoArgument);
  CHECK(flags.consume == UnitFlags::Consume::NoArgument);
  CHECK(flags.spoils == UnitFlags::Spoils::All);
}

TEST_CASE("OrderParsingUtils leaves flags unchanged for malformed flag orders")
{
  UnitFlags flags;
  flags.behind = true;
  flags.reveal = UnitFlags::Reveal::Faction;
  CHECK_FALSE(OrderParsingUtils::applyUnitFlagOrder(L"BEHIND maybe", flags));
  CHECK_FALSE(OrderParsingUtils::applyUnitFlagOrder(L"REVEAL NONE", flags));
  CHECK(flags.behind);
  CHECK(flags.reveal == UnitFlags::Reveal::Faction);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE parses unit quantity item")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20 SILV", parsed));
  
  auto otherUnit = parsed.otherUnitNumber;
  auto mode = parsed.mode;
  auto quantity = parsed.quantity;
  auto item = parsed.itemOperand;
  
  CHECK(otherUnit == 2);
  CHECK(mode == OrderParsingUtils::WarningGiveMode::Quantity);
  CHECK(quantity == 20);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE diagnoses a missing item after quantity")
{
  OrderParsingUtils::GiveTakeParseError error;

  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 42 5", parsed, &error));
  CHECK(error == OrderParsingUtils::GiveTakeParseError::MissingItem);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE NEW diagnoses a missing item after quantity")
{
  OrderParsingUtils::GiveTakeParseError error;

  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"@give new 1 3", parsed, &error));
  CHECK(error == OrderParsingUtils::GiveTakeParseError::MissingItem);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE diagnoses a missing item after ALL")
{
  OrderParsingUtils::GiveTakeParseError error;

  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 42 ALL", parsed, &error));
  CHECK(error == OrderParsingUtils::GiveTakeParseError::MissingItem);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE clears a previous missing-item error for UNIT")
{
  auto error = OrderParsingUtils::GiveTakeParseError::MissingItem;

  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 42 UNIT", parsed, &error));
  CHECK(error == OrderParsingUtils::GiveTakeParseError::None);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE parses ALL item")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 ALL SILV", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::All);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE parses ALL item EXCEPT amount")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 ALL SILV EXCEPT 15", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  auto except = parsed.exceptQuantity;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::AllExcept);
  CHECK(item == std::wstring(L"SILV"));
  CHECK(except == 15);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE permits a zero EXCEPT reserve")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 ALL SILV EXCEPT 0", parsed));
  CHECK(parsed.exceptQuantity == 0);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE rejects invalid quantities")
{
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 0 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 -1 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 999999999999999999999 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20junk SILV", parsed));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE rejects extra operands")
{
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20 SILV extra", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 ALL SILV EXCEPT 15 extra", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 ALL SILV 15", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20 SILV @repeat", parsed));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE accepts a leading repeat marker")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"@GIVE 2 20 SILV", parsed));
  CHECK(parsed.quantity == 20);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE accepts NEW unit references")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE NEW 2 20 SILV", parsed));
  
  CHECK(parsed.otherUnitIsNew == true);
  CHECK(parsed.otherUnitNumber == 2);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE preserves quoted item operands")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20 \"Hard wood\"", parsed));
  
  CHECK(parsed.itemOperandWasQuoted == true);
  CHECK(parsed.itemOperand == std::wstring(L"Hard wood"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils GIVE resets UNIT classification when parsing another order")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 UNIT", parsed));
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"GIVE 2 20 SILV", parsed));
  CHECK_FALSE(parsed.isUnitTransfer);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE parses unit quantity item")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 20 SILV", parsed));
  
  auto otherUnit = parsed.otherUnitNumber;
  auto mode = parsed.mode;
  auto quantity = parsed.quantity;
  auto item = parsed.itemOperand;
  
  CHECK(otherUnit == 2);
  CHECK(mode == OrderParsingUtils::WarningGiveMode::Quantity);
  CHECK(quantity == 20);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE parses ALL item")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL SILV", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::All);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE parses ALL item EXCEPT amount")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL SILV EXCEPT 15", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  auto except = parsed.exceptQuantity;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::AllExcept);
  CHECK(item == std::wstring(L"SILV"));
  CHECK(except == 15);
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE retains ALL item-class operands without expanding them")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL WEAPONS", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::All);
  CHECK(item == std::wstring(L"WEAPONS"));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE rejects invalid syntax")
{
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 EXCEPT 15 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 SILV 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE 2 20 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 UNIT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL SILV EXCEPT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 ALL SILV EXCEPT -1", parsed));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE rejects an explicit quantity followed by EXCEPT")
{
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 20 SILV EXCEPT 5", parsed));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE rejects invalid quantities")
{
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 0 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 999999999999999999999 SILV", parsed));
}

TEST_CASE_METHOD(GiveParserFixture, "OrderParsingUtils TAKE accepts leading repeat markers and rejects inline ones")
{
  REQUIRE(OrderParsingUtils::tryParseGiveTakeOrder(L"@TAKE FROM 2 20 SILV", parsed));
  
  auto isTake = parsed.isTake;
  auto quantity = parsed.quantity;
  
  CHECK(isTake == true);
  CHECK(quantity == 20);
  
  CHECK_FALSE(OrderParsingUtils::tryParseGiveTakeOrder(L"TAKE FROM 2 20 SILV @repeat", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT parses unit quantity item")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20 SILV", parsed));
  CHECK_FALSE(parsed.isDistribute);
  
  auto targetUnit = parsed.targetUnitNumber;
  auto mode = parsed.mode;
  auto quantity = parsed.quantity;
  auto item = parsed.itemOperand;
  
  CHECK(targetUnit == 2);
  CHECK(mode == OrderParsingUtils::WarningGiveMode::Quantity);
  CHECK(quantity == 20);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE parses unit quantity item")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20 SILV", parsed));
  CHECK(parsed.isDistribute);
  
  auto targetUnit = parsed.targetUnitNumber;
  auto mode = parsed.mode;
  auto quantity = parsed.quantity;
  auto item = parsed.itemOperand;
  
  CHECK(targetUnit == 2);
  CHECK(mode == OrderParsingUtils::WarningGiveMode::Quantity);
  CHECK(quantity == 20);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT parses ALL item")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::All);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE parses ALL item")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::All);
  CHECK(item == std::wstring(L"SILV"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT parses ALL item EXCEPT amount")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV EXCEPT 15", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  auto except = parsed.exceptQuantity;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::AllExcept);
  CHECK(item == std::wstring(L"SILV"));
  CHECK(except == 15);
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE parses ALL item EXCEPT amount")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV EXCEPT 15", parsed));
  
  auto mode = parsed.mode;
  auto item = parsed.itemOperand;
  auto except = parsed.exceptQuantity;
  
  CHECK(mode == OrderParsingUtils::WarningGiveMode::AllExcept);
  CHECK(item == std::wstring(L"SILV"));
  CHECK(except == 15);
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT rejects invalid syntax patterns")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT FROM 2 20 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 EXCEPT 15 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 SILV 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 UNIT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE rejects invalid syntax patterns")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE FROM 2 20 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 EXCEPT 15 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 SILV 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 UNIT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT rejects invalid EXCEPT specifications")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV EXCEPT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV EXCEPT -1", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20 SILV EXCEPT 5", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV EXCEPT 5 extra", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE rejects invalid EXCEPT specifications")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV EXCEPT", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV EXCEPT -1", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20 SILV EXCEPT 5", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV EXCEPT 5 extra", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT rejects invalid quantities")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 0 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 -1 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 999999999999999999999 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20junk SILV", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE rejects invalid quantities")
{
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 0 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 -1 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 999999999999999999999 SILV", parsed));
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20junk SILV", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT accepts leading repeat markers and rejects inline ones")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"@TRANSPORT 2 20 SILV", parsed));
  CHECK(parsed.quantity == 20);
  
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20 SILV @repeat", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE accepts leading repeat markers and rejects inline ones")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"@DISTRIBUTE 2 20 SILV", parsed));
  CHECK(parsed.quantity == 20);
  
  CHECK_FALSE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20 SILV @repeat", parsed));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT preserves quoted item operands")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20 \"Hard wood\"", parsed));
  
  CHECK(parsed.itemOperandWasQuoted == true);
  CHECK(parsed.itemOperand == std::wstring(L"Hard wood"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE preserves quoted item operands")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20 \"Hard wood\"", parsed));
  
  CHECK(parsed.itemOperandWasQuoted == true);
  CHECK(parsed.itemOperand == std::wstring(L"Hard wood"));
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT accepts NEW unit references")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT NEW 2 20 SILV", parsed));
  
  CHECK(parsed.targetIsNewUnit == true);
  CHECK(parsed.targetUnitNumber == 2);
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE accepts NEW unit references")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE NEW 2 20 SILV", parsed));
  
  CHECK(parsed.targetIsNewUnit == true);
  CHECK(parsed.targetUnitNumber == 2);
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils TRANSPORT clears a previous reserve when parsing quantity")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 ALL SILV EXCEPT 15", parsed));
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"TRANSPORT 2 20 SILV", parsed));
  CHECK(parsed.exceptQuantity == 0);
}

TEST_CASE_METHOD(TransportParserFixture, "OrderParsingUtils DISTRIBUTE clears a previous reserve when parsing quantity")
{
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 ALL SILV EXCEPT 15", parsed));
  REQUIRE(OrderParsingUtils::tryParseTransportOrder(L"DISTRIBUTE 2 20 SILV", parsed));
  CHECK(parsed.exceptQuantity == 0);
}




