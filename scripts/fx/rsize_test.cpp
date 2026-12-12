// RtSizeOf's own test: the 2.1.2 folder (sum-of-terms, * and /) vs the 2.1.1 broken one.
#include <cstdio>
#include <string>

int RtSizeOf(const std::string& expr, int base, int picture_size) {
    (void)base;
    std::string e;
    for (char c : expr) e += (c == '(' || c == ')') ? ' ' : c;
    int sum = 0, sign = 1, product = 1;
    std::string id;
    bool have_term = false;
    auto flush_factor = [&]() {
        if (id.empty()) return;
        if (id == "BUFFER_WIDTH" || id == "BUFFER_HEIGHT") product *= picture_size;
        else product *= std::atoi(id.c_str());
        id.clear();
    };
    auto flush_term = [&]() {
        flush_factor();
        sum += sign * product;
        sign = 1, product = 1;
        have_term = true;
    };
    for (std::size_t i = 0; i < e.size(); ++i) {
        const char c = e[i];
        if (std::isdigit((unsigned char)c)) {
            while (i < e.size() && std::isdigit((unsigned char)e[i])) id += e[i++];
            --i;
        } else if (std::isalpha((unsigned char)c) || c == '_') {
            id += c;
        } else if (c == '*') {
            flush_factor();
        } else if (c == '/') {
            flush_factor();
            std::size_t j = i + 1;
            while (j < e.size() && (e[j] == ' ' || e[j] == '\t')) ++j;   // ('X / 4': the spaces first)
            std::string den;
            while (j < e.size() && (std::isalnum((unsigned char)e[j]) || e[j] == '_')) {
                den += e[j];
                ++j;
            }
            i = j - 1;
            const int d = (den == "BUFFER_WIDTH" || den == "BUFFER_HEIGHT") ? picture_size
                          : std::atoi(den.c_str());
            if (d > 0) product /= d;
        } else if (c == '+' || c == '-') {
            flush_term();
            if (c == '-') sign = -1;
        } else if (c == ' ' || c == '\t') {
            flush_factor();
        }
    }
    flush_term();
    return have_term && sum > 0 ? sum : picture_size;
}

int main() {
    struct { const char* expr; int want; } cases[] = {
        {"BUFFER_WIDTH / 4", 408},
        {"2 * BUFFER_WIDTH", 3264},
        {"512", 512},
        {"BUFFER_WIDTH", 1632},
        {"BUFFER_WIDTH * 2 / 2", 1632},
        {"BUFFER_WIDTH / 3", 544},
    };
    int bad = 0;
    for (const auto& c : cases) {
        const int got = RtSizeOf(c.expr, 1632, 1632);
        printf("%-24s -> %5d  want %5d  %s\n", c.expr, got, c.want, got == c.want ? "OK" : "FAIL");
        if (got != c.want) ++bad;
    }
    return bad;
}
