#include "rb01.hpp"
#include <algorithm>

namespace payment_gateway {
namespace {

// Check whether the message is an applicable request.
bool is_applicable(const ParsedMessage& request) {
    if (request.mti.size() != 4)
        return false;

    // Reversal messages are exempt.
    if (request.mti[1] == '4')
        return false;

    // Only requests are applicable, not advice or responses.
    if (request.mti[2] != '0')
        return false;

    return request.present[14];
}

// Validate the format of a date field.
bool valid_format(const std::string& date) {
    return date.size() == 4 &&
        std::all_of(date.begin(), date.end(),
            [](char c) {
                return c >= '0' && c <= '9';
            });
}

// Determine whether a year is a leap year.
bool is_leap_year(int year) {
    return year % 400 == 0 ||
        (year % 4 == 0 && year % 100 != 0);
}

// Validate a calendar date.
bool valid_date(int year, int month, int day) {
    if (month < 1 || month > 12 || day < 1)
        return false;

    const int days_per_month[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    int max_day = days_per_month[month - 1];

    if (month == 2 && is_leap_year(year))
        max_day = 29;

    return day <= max_day;
}

} // namespace

std::string check_expiration(
    const ParsedMessage& request,
    int receipt_year
) {
    // Preserve behavior outside the rule's scope.
    if (!is_applicable(request))
        return "";

    // Validate field presence and format.
    if (!request.present[13] ||
        !valid_format(request.fields[13]) ||
        !valid_format(request.fields[14]))
        return "30";

    // Extract transaction date from DE13 (MMDD).
    int transaction_month =
        std::stoi(request.fields[13].substr(0, 2));

    int transaction_day =
        std::stoi(request.fields[13].substr(2, 2));

    // Extract expiration date from DE14 (YYMM).
    int expiration_year =
        2000 + std::stoi(request.fields[14].substr(0, 2));

    int expiration_month =
        std::stoi(request.fields[14].substr(2, 2));

    // Validate calendar date and expiration month.
    if (!valid_date(receipt_year,
                    transaction_month,
                    transaction_day) ||
        expiration_month < 1 ||
        expiration_month > 12)
        return "30";

    // A card remains valid throughout its expiration month.
    if (receipt_year > expiration_year ||
        (receipt_year == expiration_year &&
         transaction_month > expiration_month))
        return "54";

    return "";
}

} // namespace payment_gateway