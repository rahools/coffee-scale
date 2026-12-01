#include <unity.h>
#include "scale_units.h"

void setUp(void) {}
void tearDown(void) {}

static const scale_cal_t cal = { .offset = 1000, .counts_per_kg = 100000 }; /* 100 counts per gram */

void test_zero_load_is_zero(void)
{
    TEST_ASSERT_EQUAL_INT32(0, scale_raw_to_cg(&cal, 1000));
}

void test_100g_is_10000_cg(void)
{
    TEST_ASSERT_EQUAL_INT32(10000, scale_raw_to_cg(&cal, 1000 + 100 * 100));
}

void test_negative_load_rounds_symmetrically(void)
{
    /* 0.5 count = 0.005 g = 0.5 cg -> rounds away from zero */
    scale_cal_t c = { .offset = 0, .counts_per_kg = 200000 };
    TEST_ASSERT_EQUAL_INT32(1,  scale_raw_to_cg(&c, 1));
    TEST_ASSERT_EQUAL_INT32(-1, scale_raw_to_cg(&c, -1));
}

void test_negative_polarity_calibration(void)
{
    scale_cal_t c = { .offset = 0, .counts_per_kg = -100000 };
    TEST_ASSERT_EQUAL_INT32(10000, scale_raw_to_cg(&c, -10000));
}

void test_cal_from_known_mass(void)
{
    scale_cal_t c = {0};
    TEST_ASSERT_TRUE(scale_cal_from_known_mass(&c, 5000, 5000 + 20000, 200));
    TEST_ASSERT_EQUAL_INT32(5000, c.offset);
    TEST_ASSERT_EQUAL_INT32(100000, c.counts_per_kg);
    TEST_ASSERT_EQUAL_INT32(20000, scale_raw_to_cg(&c, 5000 + 20000));
}

void test_cal_rejects_bad_input(void)
{
    scale_cal_t c = { .offset = 7, .counts_per_kg = 9 };
    TEST_ASSERT_FALSE(scale_cal_from_known_mass(&c, 100, 100, 200));
    TEST_ASSERT_FALSE(scale_cal_from_known_mass(&c, 100, 200, 0));
    TEST_ASSERT_EQUAL_INT32(7, c.offset);
    TEST_ASSERT_EQUAL_INT32(9, c.counts_per_kg);
}

void test_sign_extend_24(void)
{
    TEST_ASSERT_EQUAL_INT32(0, scale_sign_extend_24(0));
    TEST_ASSERT_EQUAL_INT32(8388607, scale_sign_extend_24(0x7FFFFF));
    TEST_ASSERT_EQUAL_INT32(-8388608, scale_sign_extend_24(0x800000));
    TEST_ASSERT_EQUAL_INT32(-1, scale_sign_extend_24(0xFFFFFF));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_zero_load_is_zero);
    RUN_TEST(test_100g_is_10000_cg);
    RUN_TEST(test_negative_load_rounds_symmetrically);
    RUN_TEST(test_negative_polarity_calibration);
    RUN_TEST(test_cal_from_known_mass);
    RUN_TEST(test_cal_rejects_bad_input);
    RUN_TEST(test_sign_extend_24);
    return UNITY_END();
}
