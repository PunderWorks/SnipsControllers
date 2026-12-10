#include <unity.h>

#include "ina226_registers.h"
#include "power_sense.h"

void setUp(void) {}
void tearDown(void) {}

// ---- identification ---------------------------------------------------------

void test_ina226_ids_are_recognized() {
  TEST_ASSERT_TRUE(PowerSense::isIna226(0x5449, 0x2260));
  // Die made in the USA only (datasheet table note 3).
  TEST_ASSERT_TRUE(PowerSense::isIna226(0x5449, 0x2261));
}

void test_other_parts_at_the_address_are_not_an_ina226() {
  TEST_ASSERT_FALSE(PowerSense::isIna226(0x0000, 0x0000));
  TEST_ASSERT_FALSE(PowerSense::isIna226(0xFFFF, 0xFFFF));
  TEST_ASSERT_FALSE(PowerSense::isIna226(0x5449, 0x2270));  // other TI die
  TEST_ASSERT_FALSE(PowerSense::isIna226(0x4954, 0x2260));  // bytes swapped
}

// ---- configuration ----------------------------------------------------------

void test_config_values_match_the_register_table() {
  // Table 7-2: D14 reserved (1), AVG [11:9], VBUSCT [8:6], VSHCT [5:3],
  // MODE [2:0]. 16 averages = 010, 128 = 100, 1.1 ms = 100, continuous
  // shunt and bus = 111.
  TEST_ASSERT_EQUAL_HEX16(0x4527, Ina226::kBootConfig);
  TEST_ASSERT_EQUAL_HEX16(0x4927, Ina226::kRunConfig);
}

// ---- decoding ---------------------------------------------------------------

void test_shunt_register_is_two_complement_2_5_microvolts_per_count() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, PowerSense::shuntMilliamps(0, 20.0f));
  // 4000 counts = 10 mV; through 20 mOhm, 500 mA.
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 500.0f,
                           PowerSense::shuntMilliamps(4000, 20.0f));
  // The datasheet's example: -80 mV is 8300h. Through 20 mOhm, -4 A.
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -4000.0f,
                           PowerSense::shuntMilliamps(0x8300, 20.0f));
  // Full scale both ways: 7FFFh = 81.9175 mV, 8000h = -81.92 mV.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4095.875f,
                           PowerSense::shuntMilliamps(0x7FFF, 20.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -4096.0f,
                           PowerSense::shuntMilliamps(0x8000, 20.0f));
  // One count through R_SHUNT1 is 125 uA.
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.125f,
                           PowerSense::shuntMilliamps(1, 20.0f));
}

void test_bus_register_is_1_25_millivolts_per_count() {
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, PowerSense::busVolts(3200));
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.7f, PowerSense::busVolts(2960));
  // D15 isn't part of the value.
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, PowerSense::busVolts(0x8000 | 3200));
}

void test_decode_gives_cell_volts_and_current_through_r_shunt1() {
  // 3.7 V, 100 mA (2 mV across 20 mOhm = 800 counts).
  const PowerReading reading = PowerSense::decode(800, 2960);
  TEST_ASSERT_TRUE(reading.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.7f, reading.volts);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, reading.milliamps);
}

void test_decode_rejects_voltages_no_cell_gives() {
  // 0 V: no cell, or the bus not read.
  TEST_ASSERT_FALSE(PowerSense::decode(0, 0).valid);
  // 1.25 V and 5 V.
  TEST_ASSERT_FALSE(PowerSense::decode(0, 1000).valid);
  TEST_ASSERT_FALSE(PowerSense::decode(0, 4000).valid);
  // The edges of the plausible range are fine.
  TEST_ASSERT_TRUE(PowerSense::decode(0, 1600).valid);  // 2.0 V
  TEST_ASSERT_TRUE(PowerSense::decode(0, 3680).valid);  // 4.6 V
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_ina226_ids_are_recognized);
  RUN_TEST(test_other_parts_at_the_address_are_not_an_ina226);
  RUN_TEST(test_config_values_match_the_register_table);
  RUN_TEST(test_shunt_register_is_two_complement_2_5_microvolts_per_count);
  RUN_TEST(test_bus_register_is_1_25_millivolts_per_count);
  RUN_TEST(test_decode_gives_cell_volts_and_current_through_r_shunt1);
  RUN_TEST(test_decode_rejects_voltages_no_cell_gives);
  return UNITY_END();
}
