#include "rb01.hpp"
#include <iostream>
#include <string>

using namespace payment_gateway;

int failures = 0;
int total = 0;

// Construct a synthetic parsed message.
ParsedMessage make_request(
    const std::string& mti,
    const std::string& de13,
    const std::string& de14
) {
    ParsedMessage request{};
    request.mti = mti;

    request.present[13] = !de13.empty();
    request.fields[13] = de13;

    request.present[14] = !de14.empty();
    request.fields[14] = de14;

    return request;
}

// Execute a test and compare the actual and expected results.
void test(
    const std::string& name,
    const ParsedMessage& request,
    int year,
    const std::string& expected
) {
    ++total;

    const std::string actual = check_expiration(request, year);

    if (actual == expected) {
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failures;

        std::cerr << "[FAIL] " << name
                  << " Expected: '" << expected
                  << "' Actual: '" << actual << "'\n";
    }
}

int main() {
    // Valid and expired cards.
    test("Valid card",
         make_request("0100", "0615", "2612"), 2026, "");

    test("Expired card",
         make_request("0100", "0615", "2605"), 2026, "54");

    test("Future expiration year",
         make_request("0100", "0615", "2701"), 2026, "");

    // Expiration boundaries.
    test("Same expiration month",
         make_request("0100", "0615", "2606"), 2026, "");

    test("Last day of expiration month",
         make_request("0100", "0630", "2606"), 2026, "");

    test("First day after expiration month",
         make_request("0100", "0701", "2606"), 2026, "54");

    test("December into January",
         make_request("0100", "0101", "2512"), 2026, "54");

    // Invalid transaction dates.
    test("Invalid transaction month",
         make_request("0100", "1301", "2612"), 2026, "30");

    test("Invalid transaction day",
         make_request("0100", "0132", "2612"), 2026, "30");

    test("31 April",
         make_request("0100", "0431", "2612"), 2026, "30");

    test("Leap year",
         make_request("0100", "0229", "2402"), 2024, "");

    test("Non-leap year",
         make_request("0100", "0229", "2612"), 2026, "30");

    test("Non-numeric transaction date",
         make_request("0100", "06AB", "2612"), 2026, "30");

    // Invalid expiration dates.
    test("Invalid expiration month",
         make_request("0100", "0615", "2613"), 2026, "30");

    test("Zero expiration month",
         make_request("0100", "0615", "2600"), 2026, "30");

    test("Non-numeric expiration date",
         make_request("0100", "0615", "26AB"), 2026, "30");

    test("Invalid expiration length",
         make_request("0100", "0615", "261"), 2026, "30");

    // Missing fields.
    test("Missing DE13",
         make_request("0100", "", "2612"), 2026, "30");

    test("Missing DE14",
         make_request("0100", "0615", ""), 2026, "");

    test("Both dates missing",
         make_request("0100", "", ""), 2026, "");

    // Different applicable transaction types.
    test("Expired financial request",
         make_request("0200", "0615", "2605"), 2026, "54");

    test("Expired file action request",
         make_request("0300", "0615", "2605"), 2026, "54");

    test("Valid financial request",
         make_request("0200", "0615", "2612"), 2026, "");

    // Exempt messages.
    test("Reversal request",
         make_request("0400", "0615", "2605"), 2026, "");

    test("Reversal advice",
         make_request("0420", "0615", "2605"), 2026, "");

    test("Financial advice",
         make_request("0220", "0615", "2605"), 2026, "");

    test("Authorization response",
         make_request("0110", "0615", "2605"), 2026, "");

    test("Financial response",
         make_request("0210", "0615", "2605"), 2026, "");

    // Print final results.
    std::cout << "\nTotal tests: " << total << '\n';
    std::cout << "Passed: " << total - failures << '\n';
    std::cout << "Failed: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}