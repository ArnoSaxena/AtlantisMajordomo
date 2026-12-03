#include <catch2/catch_test_macros.hpp>
#include "Function/OrderParsingUtils.hpp"

struct GiveParserFixture {
  OrderParsingUtils::WarningGiveTakeOrder parsed;
};

struct TransportParserFixture {
  OrderParsingUtils::TransportOrder parsed;
};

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




