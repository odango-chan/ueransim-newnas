#include <lib/app/cli_cmd.hpp>
#include <lib/nas/cooperation.hpp>
#include <lib/nas/encode.hpp>

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

static void Require(bool condition, const std::string &message)
{
    if (!condition)
        throw std::runtime_error(message);
}

template <typename F>
static void RequireThrows(F &&fn, const std::string &message)
{
    bool threw = false;
    try
    {
        fn();
    }
    catch (const std::exception &)
    {
        threw = true;
    }
    Require(threw, message);
}

static void TestUlCapabilityVector()
{
    nas::UlCooperation msg;
    msg.messageId = 0x01;
    msg.ueCapability = OctetString::FromHex("01");
    msg.osType = 0x01;

    OctetString encoded;
    nas::EncodeNasMessage(msg, encoded);
    Require(encoded.toHexString() == "7E00E101100101180101", "UL capability vector mismatch");

    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    const auto &ul = static_cast<const nas::UlCooperation &>(*decoded);
    Require(ul.messageId == 0x01, "UL capability message ID mismatch");
    Require(ul.ueCapability && ul.ueCapability->toHexString() == "01", "UL UE Capability mismatch");
    Require(ul.osType && *ul.osType == 0x01, "UL OS Type mismatch");
}

static void TestDlCapabilityVector()
{
    nas::DlCooperation msg;
    msg.messageId = 0x01;
    msg.networkCapability = OctetString::FromHex("01");

    OctetString encoded;
    nas::EncodeNasMessage(msg, encoded);
    Require(encoded.toHexString() == "7E00E201100101", "DL capability vector mismatch");

    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    const auto &dl = static_cast<const nas::DlCooperation &>(*decoded);
    Require(dl.messageId == 0x01, "DL capability message ID mismatch");
    Require(dl.networkCapability && dl.networkCapability->toHexString() == "01", "DL Network Capability mismatch");
}

static void TestVariableLengthCapabilityIes()
{
    nas::UlCooperation ul;
    ul.messageId = 0x01;
    ul.ueCapability = OctetString::FromHex("AABBCC");
    ul.osType = 0x01;

    OctetString ulBytes;
    nas::EncodeNasMessage(ul, ulBytes);
    auto decodedUl = nas::DecodeNasMessage(OctetView{ulBytes});
    const auto &ulRoundTrip = static_cast<const nas::UlCooperation &>(*decodedUl);
    Require(ulRoundTrip.ueCapability && ulRoundTrip.ueCapability->toHexString() == "AABBCC",
            "Variable-length UE Capability IE was not preserved");

    nas::DlCooperation dl;
    dl.messageId = 0x01;
    dl.networkCapability = OctetString::FromHex("01020304");

    OctetString dlBytes;
    nas::EncodeNasMessage(dl, dlBytes);
    auto decodedDl = nas::DecodeNasMessage(OctetView{dlBytes});
    const auto &dlRoundTrip = static_cast<const nas::DlCooperation &>(*decodedDl);
    Require(dlRoundTrip.networkCapability && dlRoundTrip.networkCapability->toHexString() == "01020304",
            "Variable-length Network Capability IE was not preserved");
}

static void TestDlErrorContainerVector()
{
    nas::ApContainerEntry entry;
    entry.type = 0x1000;
    entry.pti = 1;
    entry.payloadId = 1;
    entry.flags = 0x02;
    entry.fragmentOffset = 0;
    entry.payload.appendUtf8("OK");

    nas::DlCooperation msg;
    msg.messageId = 0x02;
    msg.apContainer = nas::EncodeApContainerEntry(entry);

    OctetString encoded;
    nas::EncodeNasMessage(msg, encoded);
    Require(encoded.toHexString() == "7E00E20271000C100000080100010200004F4B",
            "DL error AP Container vector mismatch");

    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    const auto &dl = static_cast<const nas::DlCooperation &>(*decoded);
    auto entries = nas::DecodeApContainerEntries(*dl.apContainer);
    Require(entries.size() == 1 && entries[0].type == 0x1000, "DL error AP Container decode failed");
    Require(entries[0].payload.toHexString() == "4F4B", "DL error payload mismatch");
}

static void TestUlApContainerVector()
{
    nas::ApContainerEntry entry;
    entry.type = 0x0100;
    entry.pti = 1;
    entry.payloadId = 1;
    entry.flags = 0x02;
    entry.fragmentOffset = 0;
    entry.payload.appendUtf8("hello");

    nas::UlCooperation msg;
    msg.messageId = 0x02;
    msg.apContainer = nas::EncodeApContainerEntry(entry);

    OctetString encoded;
    nas::EncodeNasMessage(msg, encoded);
    Require(encoded.toHexString() == "7E00E10271000F0100000B01000102000068656C6C6F",
            "UL AP Container vector mismatch");

    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    const auto &ul = static_cast<const nas::UlCooperation &>(*decoded);
    Require(ul.messageId == 0x02 && ul.apContainer.has_value(), "UL AP Container decode failed");

    auto entries = nas::DecodeApContainerEntries(*ul.apContainer);
    Require(entries.size() == 1, "Expected one AP Container entry");
    Require(entries[0].type == 0x0100, "AP Container type mismatch");
    Require(entries[0].pti == 1 && entries[0].payloadId == 1, "AP Container correlation fields mismatch");
    Require(entries[0].flags == 0x02 && entries[0].fragmentOffset == 0, "AP Container LCP-1 flags mismatch");
    Require(entries[0].payload.toHexString() == "68656C6C6F", "AP Container payload mismatch");
}

static void TestMultipleEntriesAndEmptyPayload()
{
    nas::ApContainerEntry first;
    first.type = 0x1000;
    first.pti = 7;
    first.payloadId = 9;
    first.flags = 0x02;
    first.fragmentOffset = 0;
    first.payload = OctetString::Empty();

    nas::ApContainerEntry second;
    second.type = 0x0201;
    second.pti = 8;
    second.payloadId = 10;
    second.flags = 0x02;
    second.fragmentOffset = 0;
    second.payload.appendUtf8("dialog");

    OctetString container;
    auto firstBytes = nas::EncodeApContainerEntry(first);
    auto secondBytes = nas::EncodeApContainerEntry(second);
    container.append(firstBytes);
    container.append(secondBytes);

    auto entries = nas::DecodeApContainerEntries(container);
    Require(entries.size() == 2, "Multiple AP Container entries were not preserved");
    Require(entries[0].type == 0x1000 && entries[0].payload.length() == 0,
            "Empty error payload was not preserved");
    Require(entries[1].type == 0x0201 && entries[1].payload.toHexString() == "6469616C6F67",
            "Second AP Container entry mismatch");
}

static void TestMalformedApContainer()
{
    auto shortLength = OctetString::FromHex("01000005");
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(shortLength); },
                  "AP Container entry length below 6 must be rejected");

    auto truncatedBody = OctetString::FromHex("0100000601");
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(truncatedBody); },
                  "Truncated AP Container entry body must be rejected");

    nas::UlCooperation invalid;
    invalid.messageId = 0x01;
    invalid.ueCapability = OctetString::FromHex("01");
    invalid.osType = 0x01;
    invalid.apContainer = OctetString::Empty();
    OctetString encoded;
    RequireThrows([&]() { nas::EncodeNasMessage(invalid, encoded); },
                  "Capability message must reject an AP Container IE");
}

static std::unique_ptr<app::UeCliCommand> ParseCli(std::vector<std::string> tokens, std::string &error)
{
    std::string output;
    return app::ParseUeCliCommand(std::move(tokens), error, output);
}

static void TestCliParity()
{
    std::string error;
    auto cap = ParseCli({"cooperation", "cap"}, error);
    Require(cap && cap->present == app::UeCliCommand::COOPERATION_CAP, "cooperation cap parse failed");

    error.clear();
    auto intent = ParseCli({"cooperation", "intent", "hello", "from", "ueransim"}, error);
    Require(intent && intent->present == app::UeCliCommand::COOPERATION_AP_CONTAINER, "intent parse failed");
    Require(intent->cooperationType == 0x0100 && intent->cooperationPti == 1 &&
                intent->cooperationPayloadId == 1,
            "intent defaults mismatch");
    Require(intent->cooperationPayload == "hello from ueransim", "payload space joining mismatch");

    error.clear();
    auto raw = ParseCli({"cooperation", "0b100000010", "7", "9"}, error);
    Require(raw && raw->cooperationType == 0x0102, "binary type parsing failed");
    Require(raw->cooperationPti == 7 && raw->cooperationPayloadId == 9, "raw parameter order mismatch");
    Require(raw->cooperationPayload.empty(), "Empty payload must remain valid");

    error.clear();
    auto hex = ParseCli({"cooperation", "0x1000", "1", "2", "error", "text"}, error);
    Require(hex && hex->cooperationType == 0x1000, "hexadecimal type parsing failed");
    Require(hex->cooperationPayload == "error text", "raw payload joining mismatch");

    error.clear();
    auto invalid = ParseCli({"cooperation", "256", "256", "1"}, error);
    Require(!invalid && !error.empty(), "Out-of-range pti must be rejected");
}

int main()
{
    try
    {
        TestUlCapabilityVector();
        TestDlCapabilityVector();
        TestVariableLengthCapabilityIes();
        TestUlApContainerVector();
        TestDlErrorContainerVector();
        TestMultipleEntriesAndEmptyPayload();
        TestMalformedApContainer();
        TestCliParity();
        std::cout << "NewNAS codec and CLI tests: PASS\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "NewNAS codec and CLI tests: FAIL: " << e.what() << "\n";
        return 1;
    }
}
