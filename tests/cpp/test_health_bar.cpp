#include "harness.h"
#include "health_bar.h"

int main()
{
    CASE("One inset on all four sides and a shared pixel boundary for the two colours", "REG-292");
    const int heights[] = {240, 360, 448, 480, 540, 648, 720, 768, 1080, 1440, 2160};
    const int widths[] = {1, 3, 8, 54, 109, 218, 396, 655};
    for (unsigned h = 0; h < sizeof(heights) / sizeof(heights[0]); ++h) {
        for (unsigned w = 0; w < sizeof(widths) / sizeof(widths[0]); ++w) {
            int last = -1;
            for (int p = -1; p <= 110; ++p) {
                const health_bar::Layout b = health_bar::Make(793.75f, 41, widths[w],
                    9.0f * heights[h] / 448.0f, float(p));
                CHECK(b.right == 794 && b.top == 41);
                CHECK(b.stroke >= 1 && b.stroke * 2 < b.bottom - b.top);
                CHECK(b.left + b.stroke < b.right - b.stroke);
                CHECK(b.split >= last && b.split <= b.right - b.stroke);
                CHECK(p > 0 ? b.split > b.left + b.stroke : b.split == b.left + b.stroke);
                if (p >= 100)
                    CHECK(b.split == b.right - b.stroke);
                last = b.split;
            }
        }
    }
    CHECK(health_bar::Make(500, 32, 160, 14.46f, 50).stroke == 2);
    CHECK(health_bar::Make(500, 32, 160, 21.69f, 50).stroke == 4);
    CHECK(health_bar::Make(500, 32, 160, 21.69f, 50).split == 420);
    CASE("Narrow armour and breath bars keep the health border at each HUD scale", "REG-VITAL-66");
    for (unsigned h = 0; h < sizeof(heights) / sizeof(heights[0]); ++h) {
        const float pixels = 9.0f * heights[h] / 448.0f;
        const health_bar::Layout health = health_bar::Make(795.25f, 36, 183, pixels, 75);
        for (int fill = 0; fill <= 100; ++fill) {
            const health_bar::Layout bar = health_bar::Make(795.25f, 13, 72, pixels, float(fill));
            CHECK(health.stroke == bar.stroke && health.right == bar.right);
            CHECK(health.bottom - health.top == bar.bottom - bar.top);
            CHECK(bar.split >= bar.left + health.stroke && bar.split <= bar.right - health.stroke);
        }
    }
    return gtaind_test::Finish("health_bar");
}
