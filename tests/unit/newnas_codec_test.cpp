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

static void RequireDecodeThrows(const std::string &hex, const std::string &message)
{
    auto bytes = OctetString::FromHex(hex);
    RequireThrows([&]() { (void)nas::DecodeNasMessage(OctetView{bytes}); }, message);
}

static OctetString MakeApContainerEntryWire(uint8_t flags, uint16_t offset)
{
    OctetString entry;
    entry.appendOctet2(0x0100);
    entry.appendOctet2(6);
    entry.appendOctet(1);
    entry.appendOctet2(1);
    entry.appendOctet(flags);
    entry.appendOctet2(offset);
    return entry;
}

static void RequireNasRoundTrip(nas::PlainMmMessage &message, const std::string &expected,
                                const std::string &description)
{
    OctetString encoded;
    nas::EncodeNasMessage(message, encoded);
    Require(encoded.toHexString() == expected, description + " encode mismatch");

    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    OctetString reencoded;
    nas::EncodeNasMessage(*decoded, reencoded);
    Require(reencoded.toHexString() == expected, description + " round-trip mismatch");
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

static void TestUlLcpOneEntryEncodeBoundary()
{
    const auto encodeUl = [](OctetString container) {
        nas::UlCooperation msg;
        msg.messageId = 0x02;
        msg.apContainer = std::move(container);
        OctetString encoded;
        nas::EncodeNasMessage(msg, encoded);
    };

    encodeUl(MakeApContainerEntryWire(0x02, 0));

    OctetString multipleEntries;
    auto firstEntry = MakeApContainerEntryWire(0x02, 0);
    auto secondEntry = MakeApContainerEntryWire(0x02, 0);
    multipleEntries.append(firstEntry);
    multipleEntries.append(secondEntry);
    RequireThrows([&]() { encodeUl(std::move(multipleEntries)); },
                  "LCP-1 UL NAS encoder must reject more than one AP Container Entry");

    RequireThrows([&]() { encodeUl(MakeApContainerEntryWire(0x00, 0)); },
                  "LCP-1 UL NAS encoder must reject flags=0x00");
    RequireThrows([&]() { encodeUl(MakeApContainerEntryWire(0x04, 0)); },
                  "LCP-1 UL NAS encoder must reject flags=0x04");
    RequireThrows([&]() { encodeUl(MakeApContainerEntryWire(0x02, 1)); },
                  "LCP-1 UL NAS encoder must reject DO_NOT_FRAGMENT with non-zero offset");
}

static void TestDlAllowsMultipleEntriesAndPreservesOffsets()
{
    auto first = MakeApContainerEntryWire(0x04, 1500);
    auto second = MakeApContainerEntryWire(0x00, 3000);
    OctetString container;
    container.append(first);
    container.append(second);

    nas::DlCooperation msg;
    msg.messageId = 0x02;
    msg.apContainer = std::move(container);

    OctetString encoded;
    nas::EncodeNasMessage(msg, encoded);
    auto decoded = nas::DecodeNasMessage(OctetView{encoded});
    const auto &dl = static_cast<const nas::DlCooperation &>(*decoded);
    auto entries = nas::DecodeApContainerEntries(*dl.apContainer);

    Require(entries.size() == 2, "DL NAS encoder/decoder must preserve multiple AP Container entries");
    Require(entries[0].flags == 0x04 && entries[0].fragmentOffset == 1500,
            "DL first Entry MORE_FRAGMENT offset was not preserved");
    Require(entries[1].flags == 0x00 && entries[1].fragmentOffset == 3000,
            "DL second Entry final-fragment offset was not preserved");
}

static void TestUtf8PayloadBytes()
{
    const std::string payload = "\\xE4\\xBD\\xA0\\xE5\\xA5\\xBD";
    nas::ApContainerEntry entry;
    entry.type = 0x0100;
    entry.pti = 1;
    entry.payloadId = 1;
    entry.flags = 0x02;
    entry.fragmentOffset = 0;
    entry.payload.appendUtf8(payload);

    auto wire = nas::EncodeApContainerEntry(entry);
    Require(wire.toHexString() == "0100000C010001020000E4BDA0E5A5BD",
            "UTF-8 payload bytes must be preserved exactly");

    auto decoded = nas::DecodeApContainerEntries(wire);
    Require(decoded.size() == 1 && decoded[0].payload.toHexString() == "E4BDA0E5A5BD",
            "UTF-8 payload bytes changed during Entry decode");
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

    auto malformedUlPdu = OctetString::FromHex("7E00E10271000401000005");
    auto malformedUlMessage = nas::DecodeNasMessage(OctetView{malformedUlPdu});
    const auto &malformedUlDecoded = static_cast<const nas::UlCooperation &>(*malformedUlMessage);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(*malformedUlDecoded.apContainer); },
                  "UL receive path nested AP Container parser must reject malformed entries");

    auto malformedDlPdu = OctetString::FromHex("7E00E20271000401000005");
    auto malformedDlMessage = nas::DecodeNasMessage(OctetView{malformedDlPdu});
    const auto &malformedDlDecoded = static_cast<const nas::DlCooperation &>(*malformedDlMessage);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(*malformedDlDecoded.apContainer); },
                  "DL receive path nested AP Container parser must reject malformed entries");

    auto invalidFlagsDlPdu = OctetString::FromHex("7E00E20271000A01000006010001010000");
    auto invalidFlagsDlMessage = nas::DecodeNasMessage(OctetView{invalidFlagsDlPdu});
    const auto &invalidFlagsDlDecoded = static_cast<const nas::DlCooperation &>(*invalidFlagsDlMessage);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(*invalidFlagsDlDecoded.apContainer); },
                  "DL receive path nested AP Container parser must reject unknown flags");

    nas::UlCooperation malformedUl;
    malformedUl.messageId = 0x02;
    malformedUl.apContainer = OctetString::FromHex("01000005");
    OctetString malformedUlBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(malformedUl, malformedUlBytes); },
                  "UL NAS encoder must reject malformed AP Container entries");

    nas::DlCooperation malformedDl;
    malformedDl.messageId = 0x02;
    malformedDl.apContainer = OctetString::FromHex("01000005");
    OctetString malformedDlBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(malformedDl, malformedDlBytes); },
                  "DL NAS encoder must reject malformed AP Container entries");

    nas::UlCooperation invalidFlagsUl;
    invalidFlagsUl.messageId = 0x02;
    invalidFlagsUl.apContainer = OctetString::FromHex("01000006010001010000");
    OctetString invalidFlagsUlBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(invalidFlagsUl, invalidFlagsUlBytes); },
                  "UL NAS encoder must reject AP Container entries with unknown flags");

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


static void TestOptionalIeSemantics()
{
    nas::UlCooperation ulNone;
    ulNone.messageId = 0x01;
    RequireNasRoundTrip(ulNone, "7E00E101", "UL capability with no optional IEs");

    nas::UlCooperation ulCapabilityOnly;
    ulCapabilityOnly.messageId = 0x01;
    ulCapabilityOnly.ueCapability = OctetString::FromHex("01");
    RequireNasRoundTrip(ulCapabilityOnly, "7E00E101100101", "UL UE Capability only");

    nas::UlCooperation ulOsTypeOnly;
    ulOsTypeOnly.messageId = 0x01;
    ulOsTypeOnly.osType = 0x01;
    RequireNasRoundTrip(ulOsTypeOnly, "7E00E101180101", "UL OS Type only");

    nas::DlCooperation dlNone;
    dlNone.messageId = 0x01;
    RequireNasRoundTrip(dlNone, "7E00E201", "DL capability with no optional IE");

    nas::DlCooperation dlCapability;
    dlCapability.messageId = 0x01;
    dlCapability.networkCapability = OctetString::FromHex("01");
    RequireNasRoundTrip(dlCapability, "7E00E201100101", "DL Network Capability");

}

static void TestZeroLengthCapabilities()
{
    nas::UlCooperation ul;
    ul.messageId = 0x01;
    ul.ueCapability = OctetString::Empty();
    OctetString ulEncoded;
    RequireThrows([&]() { nas::EncodeNasMessage(ul, ulEncoded); },
                  "Zero-length UL UE Capability must be rejected");

    nas::DlCooperation dl;
    dl.messageId = 0x01;
    dl.networkCapability = OctetString::Empty();
    OctetString dlEncoded;
    RequireThrows([&]() { nas::EncodeNasMessage(dl, dlEncoded); },
                  "Zero-length DL Network Capability must be rejected");

    RequireDecodeThrows("7E00E1011000", "Zero-length UL UE Capability must be rejected on decode");
    RequireDecodeThrows("7E00E2011000", "Zero-length DL Network Capability must be rejected on decode");
}

static void TestMessageIdIeScopeAndDuplicates()
{
    RequireDecodeThrows("7E00E10103", "Unknown UL Cooperation Message ID must be rejected");
    RequireDecodeThrows("7E00E20103", "Unknown DL Cooperation Message ID must be rejected");
    RequireDecodeThrows("7E00E101FF", "Unknown UL Cooperation IE must be rejected");
    RequireDecodeThrows("7E00E201FF", "Unknown DL Cooperation IE must be rejected");

    const std::string entry = "01000006010001020000";

    RequireDecodeThrows("7E00E10171000A" + entry,
                        "UL AP Container IE must be rejected for Message ID 0x01");
    RequireDecodeThrows("7E00E102100101",
                        "UL UE Capability IE must be rejected for Message ID 0x02");
    RequireDecodeThrows("7E00E102180101",
                        "UL OS Type IE must be rejected for Message ID 0x02");
    RequireDecodeThrows("7E00E20171000A" + entry,
                        "DL AP Container IE must be rejected for Message ID 0x01");
    RequireDecodeThrows("7E00E202100101",
                        "DL Network Capability IE must be rejected for Message ID 0x02");
    RequireDecodeThrows("7E00E201180101",
                        "OS Type IE must be rejected in DL Cooperation");

    RequireDecodeThrows("7E00E101100101100101", "Duplicate UL UE Capability IE must be rejected");
    RequireDecodeThrows("7E00E101180101180101", "Duplicate UL OS Type IE must be rejected");
    RequireDecodeThrows("7E00E201100101100101", "Duplicate DL Network Capability IE must be rejected");
    RequireDecodeThrows("7E00E10271000A" + entry + "71000A" + entry,
                        "Duplicate UL AP Container IE must be rejected");
    RequireDecodeThrows("7E00E20271000A" + entry + "71000A" + entry,
                        "Duplicate DL AP Container IE must be rejected");

    RequireDecodeThrows("7E00E102", "LCP-1 UL Message ID 0x02 without AP Container must be rejected");
    RequireDecodeThrows("7E00E202", "LCP-1 DL Message ID 0x02 without AP Container must be rejected");

    nas::UlCooperation missingUlAp;
    missingUlAp.messageId = 0x02;
    OctetString missingUlApBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(missingUlAp, missingUlApBytes); },
                  "LCP-1 UL Message ID 0x02 without AP Container must be rejected during encode");

    nas::DlCooperation missingDlAp;
    missingDlAp.messageId = 0x02;
    OctetString missingDlApBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(missingDlAp, missingDlApBytes); },
                  "LCP-1 DL Message ID 0x02 without AP Container must be rejected during encode");

    nas::UlCooperation invalidUlCapability;
    invalidUlCapability.messageId = 0x01;
    invalidUlCapability.apContainer = OctetString::FromHex(entry);
    OctetString invalidUlCapabilityBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(invalidUlCapability, invalidUlCapabilityBytes); },
                  "UL AP Container must be rejected for Message ID 0x01 during encode");

    nas::UlCooperation invalidUlAp;
    invalidUlAp.messageId = 0x02;
    invalidUlAp.ueCapability = OctetString::FromHex("01");
    OctetString invalidUlApBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(invalidUlAp, invalidUlApBytes); },
                  "UL UE Capability must be rejected for Message ID 0x02 during encode");

    nas::DlCooperation invalidDlCapability;
    invalidDlCapability.messageId = 0x01;
    invalidDlCapability.apContainer = OctetString::FromHex(entry);
    OctetString invalidDlCapabilityBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(invalidDlCapability, invalidDlCapabilityBytes); },
                  "DL AP Container must be rejected for Message ID 0x01 during encode");

    nas::DlCooperation invalidDlAp;
    invalidDlAp.messageId = 0x02;
    invalidDlAp.networkCapability = OctetString::FromHex("01");
    OctetString invalidDlApBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(invalidDlAp, invalidDlApBytes); },
                  "DL Network Capability must be rejected for Message ID 0x02 during encode");
}

static void TestEmptyApContainerAndFlags()
{
    const auto empty = OctetString::Empty();
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(empty); },
                  "An empty AP Container must be rejected");

    nas::UlCooperation ulEmpty;
    ulEmpty.messageId = 0x02;
    ulEmpty.apContainer = OctetString::Empty();
    OctetString ulEmptyBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(ulEmpty, ulEmptyBytes); },
                  "An empty UL AP Container IE must be rejected");
    RequireDecodeThrows("7E00E10271000000", "An empty UL AP Container IE must be rejected on decode");

    nas::DlCooperation dlEmpty;
    dlEmpty.messageId = 0x02;
    dlEmpty.apContainer = OctetString::Empty();
    OctetString dlEmptyBytes;
    RequireThrows([&]() { nas::EncodeNasMessage(dlEmpty, dlEmptyBytes); },
                  "An empty DL AP Container IE must be rejected");
    RequireDecodeThrows("7E00E20271000000", "An empty DL AP Container IE must be rejected on decode");

    auto unknownFlags = MakeApContainerEntryWire(0x01, 0);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(unknownFlags); },
                  "Unknown AP Container flags must be rejected");
    auto combinedFlags = MakeApContainerEntryWire(0x06, 0);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(combinedFlags); },
                  "Unconfirmed AP Container flag combinations must be rejected");
    auto doNotFragmentWithOffset = MakeApContainerEntryWire(0x02, 1);
    RequireThrows([&]() { (void)nas::DecodeApContainerEntries(doNotFragmentWithOffset); },
                  "DO_NOT_FRAGMENT with a non-zero offset must be rejected");

    nas::ApContainerEntry invalidFlags;
    invalidFlags.flags = 0x01;
    RequireThrows([&]() { (void)nas::EncodeApContainerEntry(invalidFlags); },
                  "Encoder must reject unknown AP Container flags");
    invalidFlags.flags = 0x02;
    invalidFlags.fragmentOffset = 1;
    RequireThrows([&]() { (void)nas::EncodeApContainerEntry(invalidFlags); },
                  "Encoder must reject DO_NOT_FRAGMENT with a non-zero offset");

    nas::ApContainerEntry moreFragmentEntry;
    moreFragmentEntry.flags = 0x04;
    moreFragmentEntry.fragmentOffset = 1500;
    moreFragmentEntry.payload = OctetString::FromHex("AA");
    auto moreFragment = nas::EncodeApContainerEntry(moreFragmentEntry);
    auto moreEntries = nas::DecodeApContainerEntries(moreFragment);
    Require(moreEntries.size() == 1 && moreEntries[0].flags == 0x04 && moreEntries[0].fragmentOffset == 1500 &&
                moreEntries[0].payload.toHexString() == "AA",
            "MORE_FRAGMENT with a non-zero byte offset must remain valid");

    nas::ApContainerEntry finalFragmentEntry;
    finalFragmentEntry.flags = 0x00;
    finalFragmentEntry.fragmentOffset = 3000;
    finalFragmentEntry.payload = OctetString::FromHex("BB");
    auto finalFragment = nas::EncodeApContainerEntry(finalFragmentEntry);
    auto finalEntries = nas::DecodeApContainerEntries(finalFragment);
    Require(finalEntries.size() == 1 && finalEntries[0].flags == 0x00 && finalEntries[0].fragmentOffset == 3000 &&
                finalEntries[0].payload.toHexString() == "BB",
            "Final fragment with a non-zero byte offset must remain valid");

    nas::ApContainerEntry zeroPayload;
    zeroPayload.flags = 0x02;
    zeroPayload.fragmentOffset = 0;
    auto zeroPayloadEntry = nas::EncodeApContainerEntry(zeroPayload);
    auto zeroPayloadDecoded = nas::DecodeApContainerEntries(zeroPayloadEntry);
    Require(zeroPayloadDecoded.size() == 1 && zeroPayloadDecoded[0].payload.length() == 0,
            "A zero-length application payload in a non-empty Entry must remain valid");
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
    auto decimal = ParseCli({"cooperation", "258", "7", "9"}, error);
    Require(decimal && decimal->cooperationType == 258, "Decimal type parsing failed");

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
        TestUlLcpOneEntryEncodeBoundary();
        TestDlAllowsMultipleEntriesAndPreservesOffsets();
        TestDlErrorContainerVector();
        TestUtf8PayloadBytes();
        TestMultipleEntriesAndEmptyPayload();
        TestMalformedApContainer();
        TestOptionalIeSemantics();
        TestZeroLengthCapabilities();
        TestMessageIdIeScopeAndDuplicates();
        TestEmptyApContainerAndFlags();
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
