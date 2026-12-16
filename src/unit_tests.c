#include <check.h>
#include <limits.h>  // Для INT_MAX и INT_MIN
#include <stdio.h>

#include "dec_decimal.h"

static int SUCCESS = 0;
static int FAIL = 0;
static int COUNTER = 0;

void run_test(Suite *s, const char *test_name) {
  COUNTER++;
  SRunner *sr = srunner_create(s);
  srunner_run_all(sr, CK_NORMAL);
  if (srunner_ntests_failed(sr) == 0) {
    SUCCESS++;
    printf("%d - \033[1;32mSuccess %s\033[0m\n", COUNTER, test_name);
  } else {
    FAIL++;
    printf("%d - \033[1;31mFail %s\033[0m\n", COUNTER, test_name);
  }
  srunner_free(sr);
}

// ============================================================================
// БЛОК: АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ
// ============================================================================
// Сюда пойдут: dec_sub, dec_mul, dec_div

// Тест 1: Сложение простых положительных чисел без scale (100 + 250 = 350)
START_TEST(test_add_positive) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{250, 0, 0, 0}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);  // 0 — ОК
  ck_assert_int_eq(result.bits[0], 350);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 2: Сложение чисел с разными знаками (500 + (-200) = 300)
START_TEST(test_add_different_signs) {
  dec_decimal value_1 = {{500, 0, 0, 0}};
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_2 = {{200, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 300);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);  // Итоговый знак +
}
END_TEST

// Тест 3: Сложение с выравниванием масштабов (12.5 + 3.12 = 15.62)
// 12.5 -> мантисса 125, scale 1 (1 << 16)
// 3.12 -> мантисса 312, scale 2 (2 << 16)
START_TEST(test_add_different_scale) {
  dec_decimal value_1 = {{125, 0, 0, (1 << 16)}};
  dec_decimal value_2 = {{312, 0, 0, (2 << 16)}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  // 15.62 -> мантисса 1562, scale 2
  ck_assert_int_eq(result.bits[0], 1562);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  int res_scale = (result.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(res_scale, 2);
}
END_TEST

// Тест 4: Жесткое переполнение 96 бит (MAX_DECIMAL + 1)
START_TEST(test_add_overflow_to_infinity) {
  dec_decimal value_1 = {{0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0}};
  dec_decimal value_2 = {{1, 0, 0, 0}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  // По ТЗ: 1 — число слишком велико или равно бесконечности
  ck_assert_int_eq(status, 1);
}
END_TEST

// Тест 5: Уход в отрицательную бесконечность (-MAX_DECIMAL + (-1))
START_TEST(test_add_overflow_to_negative_infinity) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, sign_minus}};
  dec_decimal value_2 = {{1, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  // По ТЗ: 2 — число слишком мало или равно отрицательной бесконечности
  ck_assert_int_eq(status, 2);
}
END_TEST

// Тест 6: Банковское округление мантиссы при невозможности выравнивания вправо
// MAX_DECIMAL + 0.4 (мантисса 4, scale 1).
// 0.4 должна отброситься вниз, а статус остаться 0 (ОК), так как число
// вместится.
START_TEST(test_add_bankers_rounding_down) {
  dec_decimal value_1 = {{0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0}};
  dec_decimal value_2 = {{4, 0, 0, (1 << 16)}};
  dec_decimal result;

  int status = dec_add(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);  // Должно успешно округлиться!
  ck_assert_uint_eq((unsigned int)result.bits[0], 0xFFFFFFFF);
  ck_assert_uint_eq((unsigned int)result.bits[1], 0xFFFFFFFF);
  ck_assert_uint_eq((unsigned int)result.bits[2], 0xFFFFFFFF);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 7: Защита от передачи NULL-указателя
START_TEST(test_add_null_pointer) {
  dec_decimal value_1 = {{1, 0, 0, 0}};
  dec_decimal value_2 = {{2, 0, 0, 0}};

  int status = dec_add(value_1, value_2, NULL);

  // Код не должен упасть в Segmentation fault, а вернуть статус ошибки (!= 0)
  ck_assert_int_ne(status, 0);
}
END_TEST

// Функция сборки сьюта
Suite *get_add_suite() {
  Suite *s = suite_create("add");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_add_positive);
  tcase_add_test(tc, test_add_different_signs);
  tcase_add_test(tc, test_add_different_scale);
  tcase_add_test(tc, test_add_overflow_to_infinity);
  tcase_add_test(tc, test_add_overflow_to_negative_infinity);
  tcase_add_test(tc, test_add_bankers_rounding_down);
  tcase_add_test(tc, test_add_null_pointer);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Простое вычитание без знаков и масштабов (500 - 150 = 350)
START_TEST(test_sub_positive) {
  dec_decimal value_1 = {{500, 0, 0, 0}};
  dec_decimal value_2 = {{150, 0, 0, 0}};
  dec_decimal result;

  int status = dec_sub(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 350);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 2: Вычитание из меньшего большее (100 - 250 = -150)
START_TEST(test_sub_to_negative) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{250, 0, 0, 0}};
  dec_decimal result;

  int status = dec_sub(value_1, value_2, &result);

  int sign_minus = (int)((unsigned int)1 << 31);
  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 150);  // Модуль разности
  ck_assert_int_eq(result.bits[3], sign_minus);  // Должен появиться знак минус
}
END_TEST

// Тест 3: Вычитание отрицательного числа (математически: 100 - (-50) = 150)
START_TEST(test_sub_minus_minus) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_2 = {{50, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_sub(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 150);  // 100 + 50 = 150
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 4: Жесткое переполнение в отрицательную сторону (-MAX_DECIMAL - 1)
START_TEST(test_sub_overflow_negative) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, sign_minus}};
  dec_decimal value_2 = {{1, 0, 0, 0}};  // Вычитаем положительную 1
  dec_decimal result;

  int status = dec_sub(value_1, value_2, &result);

  // По примечаниям к ТЗ: 2 — число слишком мало или равно отрицательной
  // бесконечности
  ck_assert_int_eq(status, 2);
}
END_TEST

// Тест 5: Защита от NULL
START_TEST(test_sub_null) {
  dec_decimal value_1 = {{10, 0, 0, 0}};
  dec_decimal value_2 = {{5, 0, 0, 0}};
  int status = dec_sub(value_1, value_2, NULL);
  ck_assert_int_ne(status, 0);  // Используем правильный макрос ne
}
END_TEST

Suite *get_sub_suite() {
  Suite *s = suite_create("sub");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_sub_positive);
  tcase_add_test(tc, test_sub_to_negative);
  tcase_add_test(tc, test_sub_minus_minus);
  tcase_add_test(tc, test_sub_overflow_negative);
  tcase_add_test(tc, test_sub_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Обычное умножение целых чисел (25 * 4 = 100)
START_TEST(test_mul_basic) {
  dec_decimal value_1 = {{25, 0, 0, 0}};
  dec_decimal value_2 = {{4, 0, 0, 0}};
  dec_decimal result;

  int status = dec_mul(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);  // 0 — ОК
  ck_assert_int_eq(result.bits[0], 100);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 2: Умножение чисел с разными знаками (50 * -3 = -150)
START_TEST(test_mul_different_signs) {
  dec_decimal value_1 = {{50, 0, 0, 0}};
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_2 = {{3, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_mul(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 150);
  ck_assert_int_eq(result.bits[3] & 0x80000000, 0x80000000);  // Ожидаем минус
}
END_TEST

// Тест 3: Сложение масштабов при умножении дробных (1.5 * 0.2 = 0.30)
// 1.5 -> мантисса 15, scale 1 (1 << 16)
// 0.2 -> мантисса 2, scale 1 (1 << 16)
START_TEST(test_mul_scale_add) {
  dec_decimal value_1 = {{15, 0, 0, (1 << 16)}};
  dec_decimal value_2 = {{2, 0, 0, (1 << 16)}};
  dec_decimal result;

  int status = dec_mul(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  // Масштабы складываются: 1 + 1 = 2. Мантисса: 15 * 2 = 30 (0.30)
  ck_assert_int_eq(result.bits[0], 30);
  int res_scale = (result.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(res_scale, 2);
}
END_TEST

// Тест 4: Переполнение максимального значения (MAX_DECIMAL * 2)
START_TEST(test_mul_overflow_to_infinity) {
  dec_decimal value_1 = {{0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0}};
  dec_decimal value_2 = {{2, 0, 0, 0}};
  dec_decimal result;

  int status = dec_mul(value_1, value_2, &result);

  // По ТЗ на скриншоте: 1 — число слишком велико или равно бесконечности
  ck_assert_int_eq(status, 1);
}
END_TEST

// Тест 5: Защита от NULL
START_TEST(test_mul_null) {
  dec_decimal value_1 = {{5, 0, 0, 0}};
  dec_decimal value_2 = {{5, 0, 0, 0}};
  int status = dec_mul(value_1, value_2, NULL);
  ck_assert_int_ne(status, 0);
}
END_TEST

Suite *get_mul_suite() {
  Suite *s = suite_create("mul");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_mul_basic);
  tcase_add_test(tc, test_mul_different_signs);
  tcase_add_test(tc, test_mul_scale_add);
  tcase_add_test(tc, test_mul_overflow_to_infinity);
  tcase_add_test(tc, test_mul_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Обычное деление нацело (100 / 4 = 25)
START_TEST(test_div_basic) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{4, 0, 0, 0}};
  dec_decimal result;

  int status = dec_div(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 25);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 2: Критический случай по ТЗ — Деление на 0 (код ошибки 3)
START_TEST(test_div_by_zero) {
  dec_decimal value_1 = {{50, 0, 0, 0}};
  dec_decimal value_2 = {{0, 0, 0, 0}};  // Чистый ноль
  dec_decimal result;

  int status = dec_div(value_1, value_2, &result);

  // Согласно правилу со скриншота: 3 — деление на 0.
  ck_assert_int_eq(status, 3);
}
END_TEST

// Тест 3: Деление с получением дробной части (5 / 2 = 2.5)
START_TEST(test_div_with_fraction) {
  dec_decimal value_1 = {{5, 0, 0, 0}};
  dec_decimal value_2 = {{2, 0, 0, 0}};
  dec_decimal result;

  int status = dec_div(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  // Ожидаем 2.5 -> мантисса 25, scale 1
  ck_assert_int_eq(result.bits[0], 25);
  int res_scale = (result.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(res_scale, 1);
}
END_TEST

// Тест 4: Деление отрицательных чисел (-10 / -2 = 5)
START_TEST(test_div_minus_on_minus) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{10, 0, 0, sign_minus}};
  dec_decimal value_2 = {{2, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_div(value_1, value_2, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 5);
  ck_assert_int_eq(result.bits[3] & 0x80000000, 0);  // Минус на минус дает плюс
}
END_TEST

Suite *get_div_suite() {
  Suite *s = suite_create("div");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_div_basic);
  tcase_add_test(tc, test_div_by_zero);
  tcase_add_test(tc, test_div_with_fraction);
  tcase_add_test(tc, test_div_minus_on_minus);

  suite_add_tcase(s, tc);
  return s;
}

// ============================================================================
// БЛОК: ОПЕРАТОРЫ СРАВНЕНИЯ
// ============================================================================

// Тест 1: Одинаковые целые числа (123 == 123 -> TRUE)
START_TEST(test_is_equal_basic_true) {
  dec_decimal value_1 = {{123, 0, 0, 0}};
  dec_decimal value_2 = {{123, 0, 0, 0}};

  int result = dec_is_equal(value_1, value_2);
  ck_assert_int_eq(result, 1);  // 1 — TRUE
}
END_TEST

// Тест 2: Разные целые числа (123 == 456 -> FALSE)
START_TEST(test_is_equal_basic_false) {
  dec_decimal value_1 = {{123, 0, 0, 0}};
  dec_decimal value_2 = {{456, 0, 0, 0}};

  int result = dec_is_equal(value_1, value_2);
  ck_assert_int_eq(result, 0);  // 0 — FALSE
}
END_TEST

// Тест 3: Разные масштабы, но равны математически (1.2 == 1.20 -> TRUE)
START_TEST(test_is_equal_different_scale_true) {
  dec_decimal value_1 = {{12, 0, 0, (1 << 16)}};   // 1.2
  dec_decimal value_2 = {{120, 0, 0, (2 << 16)}};  // 1.20

  int result = dec_is_equal(value_1, value_2);
  ck_assert_int_eq(result, 1);
}
END_TEST

// Тест 4: Сравнение положительного и отрицательного нуля (+0 == -0 -> TRUE)
START_TEST(test_is_equal_zeros_true) {
  dec_decimal value_1 = {{0, 0, 0, 0}};
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_2 = {{0, 0, 0, sign_minus}};

  int result = dec_is_equal(value_1, value_2);
  ck_assert_int_eq(result, 1);
}
END_TEST

Suite *get_is_equal_suite() {
  Suite *s = suite_create("is_equal");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_is_equal_basic_true);
  tcase_add_test(tc, test_is_equal_basic_false);
  tcase_add_test(tc, test_is_equal_different_scale_true);
  tcase_add_test(tc, test_is_equal_zeros_true);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Сравнение простых положительных чисел (50 < 100 -> TRUE)
START_TEST(test_is_less_positive_true) {
  dec_decimal value_1 = {{50, 0, 0, 0}};
  dec_decimal value_2 = {{100, 0, 0, 0}};

  int result = dec_is_less(value_1, value_2);
  ck_assert_int_eq(result, 1);
}
END_TEST

// Тест 2: Отрицательное число всегда меньше положительного (-10 < 5 -> TRUE)
START_TEST(test_is_less_negative_and_positive) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{10, 0, 0, sign_minus}};  // -10
  dec_decimal value_2 = {{5, 0, 0, 0}};            // +5

  int result = dec_is_less(value_1, value_2);
  ck_assert_int_eq(result, 1);
}
END_TEST

// Тест 3: Сравнение двух отрицательных чисел (-50 < -20 -> TRUE)
START_TEST(test_is_less_two_negatives) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{50, 0, 0, sign_minus}};  // -50
  dec_decimal value_2 = {{20, 0, 0, sign_minus}};  // -20

  int result = dec_is_less(value_1, value_2);
  ck_assert_int_eq(result, 1);
}
END_TEST

// Тест 4: Равные числа не могут быть меньше друг друга (100 < 100 -> FALSE)
START_TEST(test_is_less_equal_false) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{100, 0, 0, 0}};

  int result = dec_is_less(value_1, value_2);
  ck_assert_int_eq(result, 0);
}
END_TEST

Suite *get_is_less_suite() {
  Suite *s = suite_create("is_less");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_is_less_positive_true);
  tcase_add_test(tc, test_is_less_negative_and_positive);
  tcase_add_test(tc, test_is_less_two_negatives);
  tcase_add_test(tc, test_is_less_equal_false);

  suite_add_tcase(s, tc);
  return s;
}

START_TEST(test_is_greater_basic_true) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{50, 0, 0, 0}};
  ck_assert_int_eq(dec_is_greater(value_1, value_2), 1);  // 100 > 50 -> TRUE
}
END_TEST

START_TEST(test_is_greater_basic_false) {
  dec_decimal value_1 = {{30, 0, 0, 0}};
  dec_decimal value_2 = {{80, 0, 0, 0}};
  ck_assert_int_eq(dec_is_greater(value_1, value_2), 0);  // 30 > 80 -> FALSE
}
END_TEST

START_TEST(test_is_greater_negatives) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value_1 = {{20, 0, 0, sign_minus}};         // -20
  dec_decimal value_2 = {{70, 0, 0, sign_minus}};         // -70
  ck_assert_int_eq(dec_is_greater(value_1, value_2), 1);  // -20 > -70 -> TRUE
}
END_TEST

Suite *get_is_greater_suite() {
  Suite *s = suite_create("is_greater");
  TCase *tc = tcase_create("core");
  tcase_add_test(tc, test_is_greater_basic_true);
  tcase_add_test(tc, test_is_greater_basic_false);
  tcase_add_test(tc, test_is_greater_negatives);
  suite_add_tcase(s, tc);
  return s;
}

START_TEST(test_is_greater_or_equal_greater) {
  dec_decimal value_1 = {{15, 0, 0, 0}};
  dec_decimal value_2 = {{10, 0, 0, 0}};
  ck_assert_int_eq(dec_is_greater_or_equal(value_1, value_2),
                   1);  // 15 >= 10 -> TRUE
}
END_TEST

START_TEST(test_is_greater_or_equal_equal) {
  dec_decimal value_1 = {{42, 0, 0, 0}};
  dec_decimal value_2 = {{42, 0, 0, 0}};
  ck_assert_int_eq(dec_is_greater_or_equal(value_1, value_2),
                   1);  // 42 >= 42 -> TRUE
}
END_TEST

START_TEST(test_is_greater_or_equal_false) {
  dec_decimal value_1 = {{5, 0, 0, 0}};
  dec_decimal value_2 = {{50, 0, 0, 0}};
  ck_assert_int_eq(dec_is_greater_or_equal(value_1, value_2),
                   0);  // 5 >= 50 -> FALSE
}
END_TEST

Suite *get_is_greater_or_equal_suite() {
  Suite *s = suite_create("is_greater_or_equal");
  TCase *tc = tcase_create("core");
  tcase_add_test(tc, test_is_greater_or_equal_greater);
  tcase_add_test(tc, test_is_greater_or_equal_equal);
  tcase_add_test(tc, test_is_greater_or_equal_false);
  suite_add_tcase(s, tc);
  return s;
}

START_TEST(test_is_less_or_equal_less) {
  dec_decimal value_1 = {{7, 0, 0, 0}};
  dec_decimal value_2 = {{14, 0, 0, 0}};
  ck_assert_int_eq(dec_is_less_or_equal(value_1, value_2),
                   1);  // 7 <= 14 -> TRUE
}
END_TEST

START_TEST(test_is_less_or_equal_equal) {
  dec_decimal value_1 = {{100, 0, 0, 0}};
  dec_decimal value_2 = {{100, 0, 0, 0}};
  ck_assert_int_eq(dec_is_less_or_equal(value_1, value_2),
                   1);  // 100 <= 100 -> TRUE
}
END_TEST

START_TEST(test_is_less_or_equal_false) {
  dec_decimal value_1 = {{20, 0, 0, 0}};
  dec_decimal value_2 = {{10, 0, 0, 0}};
  ck_assert_int_eq(dec_is_less_or_equal(value_1, value_2),
                   0);  // 20 <= 10 -> FALSE
}
END_TEST

Suite *get_is_less_or_equal_suite() {
  Suite *s = suite_create("is_less_or_equal");
  TCase *tc = tcase_create("core");
  tcase_add_test(tc, test_is_less_or_equal_less);
  tcase_add_test(tc, test_is_less_or_equal_equal);
  tcase_add_test(tc, test_is_less_or_equal_false);
  suite_add_tcase(s, tc);
  return s;
}

START_TEST(test_is_not_equal_true) {
  dec_decimal value_1 = {{10, 0, 0, 0}};
  dec_decimal value_2 = {{20, 0, 0, 0}};
  ck_assert_int_eq(dec_is_not_equal(value_1, value_2), 1);  // 10 != 20 -> TRUE
}
END_TEST

START_TEST(test_is_not_equal_false) {
  dec_decimal value_1 = {{77, 0, 0, 0}};
  dec_decimal value_2 = {{77, 0, 0, 0}};
  ck_assert_int_eq(dec_is_not_equal(value_1, value_2), 0);  // 77 != 77 -> FALSE
}
END_TEST

Suite *get_is_not_equal_suite() {
  Suite *s = suite_create("is_not_equal");
  TCase *tc = tcase_create("core");
  tcase_add_test(tc, test_is_not_equal_true);
  tcase_add_test(tc, test_is_not_equal_false);
  suite_add_tcase(s, tc);
  return s;
}

// ============================================================================
// БЛОК: ПРЕОБРАЗОВАТЕЛИ
// ============================================================================

// Тест 1: Конвертация обычного положительного числа
START_TEST(test_from_int_to_decimal_positive) {
  int src = 123456789;
  dec_decimal dst;

  int result = dec_from_int_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);  // 0 — успех преобразования
  ck_assert_int_eq(dst.bits[0], 123456789);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  ck_assert_int_eq(dst.bits[3], 0);  // Знак плюс (0), scale (0)
}
END_TEST

// Тест 2: Конвертация нуля
START_TEST(test_from_int_to_decimal_zero) {
  int src = 0;
  dec_decimal dst;

  int result = dec_from_int_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  ck_assert_int_eq(dst.bits[0], 0);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  ck_assert_int_eq(dst.bits[3], 0);
}
END_TEST

// Тест 3: Конвертация отрицательного числа
START_TEST(test_from_int_to_decimal_negative) {
  int src = -987654321;
  dec_decimal dst;

  int result = dec_from_int_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  ck_assert_int_eq(dst.bits[0], 987654321);  // Хранится модуль числа
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  // Проверяем бит знака (31-й бит в bits[3] должен быть равен 1)
  // 0x80000000 указывает на выставленный бит знака минус
  ck_assert_int_eq(dst.bits[3] & 0x80000000, 0x80000000);
}
END_TEST

// Тест 4: Максимальное значение int
START_TEST(test_from_int_to_decimal_max) {
  int src = INT_MAX;
  dec_decimal dst;

  int result = dec_from_int_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  ck_assert_int_eq(dst.bits[0], INT_MAX);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  ck_assert_int_eq(dst.bits[3], 0);
}
END_TEST

// Тест 5: Минимальное значение int (Критический случай для знака)
START_TEST(test_from_int_to_decimal_min) {
  int src = INT_MIN;  // -2147483648
  dec_decimal dst;

  int result = dec_from_int_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  // Модуль INT_MIN равен 2147483648 (в шестнадцатеричной системе это
  // 0x80000000)
  ck_assert_uint_eq((unsigned int)dst.bits[0], 0x80000000);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  ck_assert_int_eq(dst.bits[3] & 0x80000000, 0x80000000);  // Минус
}
END_TEST

// Тест 6: Проверка на передачу NULL-указателя (Ошибка конвертации)
START_TEST(test_from_int_to_decimal_null) {
  int src = 100;
  int result = dec_from_int_to_decimal(src, NULL);
  ck_assert_int_eq(result, 1);  // 1 — ошибка преобразования
}
END_TEST

Suite *get_from_int_to_decimal_suite() {
  Suite *s = suite_create("from_int_to_decimal");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_from_int_to_decimal_positive);
  tcase_add_test(tc, test_from_int_to_decimal_zero);
  tcase_add_test(tc, test_from_int_to_decimal_negative);
  tcase_add_test(tc, test_from_int_to_decimal_max);
  tcase_add_test(tc, test_from_int_to_decimal_min);
  tcase_add_test(tc, test_from_int_to_decimal_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Перевод обычного дробного числа
START_TEST(test_from_float_to_decimal_basic) {
  float src = 12.34567f;
  dec_decimal dst;

  int result = dec_from_float_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);  // Ожидаем успех (0)
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);

  // Проверяем масштаб (scale). Для 12.34567 мантисса станет 1234567, а scale =
  // 5 Биты 16-23 в bits[3] должны содержать число 5
  int scale = (dst.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(scale, 5);

  // Знак должен быть положительным (31-й бит равен 0)
  ck_assert_int_eq(dst.bits[3] & 0x80000000, 0);
}
END_TEST

// Тест 2: Перевод отрицательного дробного числа
START_TEST(test_from_float_to_decimal_negative) {
  float src = -0.1234567f;
  dec_decimal dst;

  int result = dec_from_float_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);

  // Для -0.1234567 мантисса станет 1234567, а scale = 7
  int scale = (dst.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(scale, 7);

  // Проверяем бит знака минус в bits[3]
  ck_assert_int_eq(dst.bits[3] & 0x80000000, 0x80000000);
}
END_TEST

// Те_ст 3: Перевод чистого нуля типа float
START_TEST(test_from_float_to_decimal_zero) {
  float src = 0.0f;
  dec_decimal dst;

  int result = dec_from_float_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  ck_assert_int_eq(dst.bits[0], 0);
  ck_assert_int_eq(dst.bits[1], 0);
  ck_assert_int_eq(dst.bits[2], 0);
  ck_assert_int_eq(dst.bits[3], 0);  // И знак, и масштаб должны обнулиться
}
END_TEST

// Тест 4: Проверка округления до 7 значащих цифр
// Число содержит 9 значащих цифр. Ваша функция должна округлить его до 7
// разрядов (123.4568)
START_TEST(test_from_float_to_decimal_rounding) {
  float src = 123.456789f;
  dec_decimal dst;

  int result = dec_from_float_to_decimal(src, &dst);

  ck_assert_int_eq(result, 0);
  // 123.456789 округляется до 123.4568, мантисса без точки = 1234568, scale = 4
  ck_assert_int_eq(dst.bits[0], 1234568);
  int scale = (dst.bits[3] >> 16) & 0xFF;
  ck_assert_int_eq(scale, 4);
}
END_TEST

// Тест 5: Проверка на передачу NULL-указателя
START_TEST(test_from_float_to_decimal_null) {
  float src = 5.5f;
  int result = dec_from_float_to_decimal(src, NULL);
  ck_assert_int_eq(result, 1);  // Ожидаем ошибку компиляции (1)
}
END_TEST

// Функция упаковки тестов float в Suite
Suite *get_from_float_to_decimal_suite() {
  Suite *s = suite_create("from_float_to_decimal");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_from_float_to_decimal_basic);
  tcase_add_test(tc, test_from_float_to_decimal_negative);
  tcase_add_test(tc, test_from_float_to_decimal_zero);
  tcase_add_test(tc, test_from_float_to_decimal_rounding);
  tcase_add_test(tc, test_from_float_to_decimal_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Конвертация обычного положительного целого числа
START_TEST(test_from_decimal_to_int_basic) {
  dec_decimal src = {{12345, 0, 0, 0}};
  int dst = 0;

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 0);  // 0 — успех
  ck_assert_int_eq(dst, 12345);
}
END_TEST

// Тест 2: Отбрасывание дробной части по ТЗ (0.9 -> 0)
// 0.9 -> мантисса 9, scale 1 (1 << 16)
START_TEST(test_from_decimal_to_int_truncate_positive) {
  dec_decimal src = {{9, 0, 0, (1 << 16)}};
  int dst = -1;  // Запишем мусор для проверки зануления

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(dst, 0);  // Дробь отброшена, получилось 0
}
END_TEST

// Те_ст 3: Отбрасывание дробной части у отрицательного числа (-12.75 -> -12)
// -12.75 -> мантисса 1275, scale 2 (2 << 16), знак минус
START_TEST(test_from_decimal_to_int_truncate_negative) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal src = {{1275, 0, 0, sign_minus | (2 << 16)}};
  int dst = 0;

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(dst, -12);  // Ожидаем строго -12
}
END_TEST

// Тест 4: Проверка пограничного INT_MAX
START_TEST(test_from_decimal_to_int_max) {
  dec_decimal src = {{INT_MAX, 0, 0, 0}};
  int dst = 0;

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(dst, INT_MAX);
}
END_TEST

// Тест 5: Проверка пограничного INT_MIN (Критический случай)
START_TEST(test_from_decimal_to_int_min) {
  int sign_minus = (int)((unsigned int)1 << 31);
  // Модуль INT_MIN равен 2147483648 (0x80000000)
  dec_decimal src = {{0x80000000, 0, 0, sign_minus}};
  int dst = 0;

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(dst, INT_MIN);
}
END_TEST

// Тест 6: Ошибка переполнения (Число больше, чем вмещает int)
// Зададим значение в bits[1] — число гарантированно превысит 2 миллиарда
START_TEST(test_from_decimal_to_int_overflow) {
  dec_decimal src = {{0, 1, 0, 0}};
  int dst = 0;

  int status = dec_from_decimal_to_int(src, &dst);

  ck_assert_int_eq(status, 1);  // 1 — ошибка конвертации
}
END_TEST

// Тест 7: Защита от передачи NULL-указателя
START_TEST(test_from_decimal_to_int_null) {
  dec_decimal src = {{100, 0, 0, 0}};

  int status = dec_from_decimal_to_int(src, NULL);

  ck_assert_int_eq(status, 1);
}
END_TEST

// Функция сборки сьюта
Suite *get_from_decimal_to_int_suite() {
  Suite *s = suite_create("from_decimal_to_int");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_from_decimal_to_int_basic);
  tcase_add_test(tc, test_from_decimal_to_int_truncate_positive);
  tcase_add_test(tc, test_from_decimal_to_int_truncate_negative);
  tcase_add_test(tc, test_from_decimal_to_int_max);
  tcase_add_test(tc, test_from_decimal_to_int_min);
  tcase_add_test(tc, test_from_decimal_to_int_overflow);
  tcase_add_test(tc, test_from_decimal_to_int_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Конвертация простого положительного числа (12345.0)
START_TEST(test_from_decimal_to_float_basic) {
  dec_decimal src = {{12345, 0, 0, 0}};
  float dst = 0.0f;

  int status = dec_from_decimal_to_float(src, &dst);

  ck_assert_int_eq(status, 0);  // 0 — успех
  ck_assert_float_eq(dst, 12345.0f);
}
END_TEST

// Тест 2: Дробное число с масштабом (12.3456)
// мантисса 123456, scale 4 (4 << 16)
START_TEST(test_from_decimal_to_float_with_scale) {
  dec_decimal src = {{123456, 0, 0, (4 << 16)}};
  float dst = 0.0f;

  int status = dec_from_decimal_to_float(src, &dst);

  ck_assert_int_eq(status, 0);
  // Проверяем с допустимой погрешностью float (в пределах 1e-6)
  ck_assert_float_eq_tol(dst, 12.3456f, 1e-6);
}
END_TEST

// Тест 3: Отрицательное дробное число (-0.000123)
// мантисса 123, scale 6 (6 << 16), знак минус
START_TEST(test_from_decimal_to_float_negative) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal src = {{123, 0, 0, sign_minus | (6 << 16)}};
  float dst = 0.0f;

  int status = dec_from_decimal_to_float(src, &dst);

  ck_assert_int_eq(status, 0);
  ck_assert_float_eq_tol(dst, -0.000123f, 1e-7);
}
END_TEST

// Тест 4: Передача NULL-указателя
START_TEST(test_from_decimal_to_float_null) {
  dec_decimal src = {{100, 0, 0, 0}};

  int status = dec_from_decimal_to_float(src, NULL);

  ck_assert_int_eq(status, 1);  // 1 — ошибка конвертации
}
END_TEST

// Функция сборки сьюта
Suite *get_from_decimal_to_float_suite() {
  Suite *s = suite_create("from_decimal_to_float");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_from_decimal_to_float_basic);
  tcase_add_test(tc, test_from_decimal_to_float_with_scale);
  tcase_add_test(tc, test_from_decimal_to_float_negative);
  tcase_add_test(tc, test_from_decimal_to_float_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Положительное дробное число (123.45 -> 123)
START_TEST(test_floor_positive) {
  dec_decimal value = {{12345, 0, 0, (2 << 16)}};  // 123.45
  dec_decimal result;

  int status = dec_floor(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 123);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 2: Коварное отрицательное дробное число (-123.45 -> -124)
START_TEST(test_floor_negative) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value = {{12345, 0, 0, sign_minus | (2 << 16)}};  // -123.45
  dec_decimal result;

  int status = dec_floor(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 124);  // Модуль должен вырасти до 124
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3],
                   sign_minus);  // Знак минус сохраняется, scale = 0
}
END_TEST

// Тест 3: Отрицательное, но уже целое число (-50.0 -> -50, вычитания единицы
// быть не должно)
START_TEST(test_floor_negative_already_int) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value = {{50, 0, 0, sign_minus}};  // -50
  dec_decimal result;

  int status = dec_floor(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 50);  // Должно остаться 50
  ck_assert_int_eq(result.bits[3], sign_minus);
}
END_TEST

// Тест 4: Защита от NULL
START_TEST(test_floor_null) {
  dec_decimal value = {{10, 0, 0, 0}};
  int status = dec_floor(value, NULL);
  ck_assert_int_eq(status, 1);
}
END_TEST

Suite *get_floor_suite() {
  Suite *s = suite_create("floor");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_floor_positive);
  tcase_add_test(tc, test_floor_negative);
  tcase_add_test(tc, test_floor_negative_already_int);
  tcase_add_test(tc, test_floor_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Округление положительного числа в меньшую сторону (12.34 -> 12)
START_TEST(test_round_positive_down) {
  dec_decimal value = {{1234, 0, 0, (2 << 16)}};  // 12.34
  dec_decimal result;

  int status = dec_round(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 12);
  ck_assert_int_eq(result.bits[3], 0);  // scale = 0
}
END_TEST

// Тест 2: Округление положительного числа в большую сторону (12.65 -> 13)
START_TEST(test_round_positive_up) {
  dec_decimal value = {{1265, 0, 0, (2 << 16)}};  // 12.65
  dec_decimal result;

  int status = dec_round(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 13);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 3: Округление отрицательного числа (-5.8 -> -6)
START_TEST(test_round_negative_up) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value = {{58, 0, 0, sign_minus | (1 << 16)}};  // -5.8
  dec_decimal result;

  int status = dec_round(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 6);  // Модуль вырос до 6
  ck_assert_int_eq(result.bits[3], sign_minus);  // Минус сохранился
}
END_TEST

// Тест 4: Число ровно с половиной пограничное (0.5 -> 1)
START_TEST(test_round_half) {
  dec_decimal value = {{5, 0, 0, (1 << 16)}};  // 0.5
  dec_decimal result;

  int status = dec_round(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 1);
}
END_TEST

// Тест 5: Защита от передачи NULL
START_TEST(test_round_null) {
  dec_decimal value = {{100, 0, 0, 0}};
  int status = dec_round(value, NULL);
  ck_assert_int_eq(status, 1);
}
END_TEST

// Сборка сьюта
Suite *get_round_suite() {
  Suite *s = suite_create("round");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_round_positive_down);
  tcase_add_test(tc, test_round_positive_up);
  tcase_add_test(tc, test_round_negative_up);
  tcase_add_test(tc, test_round_half);
  tcase_add_test(tc, test_round_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Обычное положительное дробное число (123.456 -> 123)
START_TEST(test_truncate_positive_fraction) {
  // 123.456 -> мантисса 123456, scale 3 (3 << 16)
  dec_decimal value = {{123456, 0, 0, (3 << 16)}};
  dec_decimal result;

  int status = dec_truncate(value, &result);

  ck_assert_int_eq(status, 0);            // Ожидаем 0 (ОК)
  ck_assert_int_eq(result.bits[0], 123);  // Дробь отброшена
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);  // scale должен стать 0
}
END_TEST

// Тест 2: Отрицательное дробное число (-99.99 -> -99)
START_TEST(test_truncate_negative_fraction) {
  int sign_minus = (int)((unsigned int)1 << 31);
  // -99.99 -> мантисса 9999, scale 2, знак минус
  dec_decimal value = {{9999, 0, 0, sign_minus | (2 << 16)}};
  dec_decimal result;

  int status = dec_truncate(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 99);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3],
                   sign_minus);  // Знак минус должен сохраниться, scale = 0
}
END_TEST

// Тест 3: Число, у которого вообще нет дробной части (555 -> 555)
START_TEST(test_truncate_already_int) {
  dec_decimal value = {{555, 0, 0, 0}};
  dec_decimal result;

  int status = dec_truncate(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 555);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);
}
END_TEST

// Тест 4: Защита от передачи NULL
START_TEST(test_truncate_null) {
  dec_decimal value = {{10, 0, 0, 0}};

  int status = dec_truncate(value, NULL);

  ck_assert_int_eq(status, 1);  // 1 — ошибка вычисления
}
END_TEST

// Функция сборки сьюта truncate
Suite *get_truncate_suite() {
  Suite *s = suite_create("truncate");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_truncate_positive_fraction);
  tcase_add_test(tc, test_truncate_negative_fraction);
  tcase_add_test(tc, test_truncate_already_int);
  tcase_add_test(tc, test_truncate_null);

  suite_add_tcase(s, tc);
  return s;
}

// Тест 1: Инверсия положительного числа (15.5 -> -15.5)
START_TEST(test_negate_positive) {
  // 15.5 -> мантисса 155, scale 1 (1 << 16)
  dec_decimal value = {{155, 0, 0, (1 << 16)}};
  dec_decimal result;

  int status = dec_negate(value, &result);

  int sign_minus = (int)((unsigned int)1 << 31);
  ck_assert_int_eq(status, 0);  // Ожидаем 0 (ОК)
  ck_assert_int_eq(result.bits[0], 155);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(
      result.bits[3],
      sign_minus | (1 << 16));  // Должен появиться минус, scale остался
}
END_TEST

// Тест 2: Инверсия отрицательного числа (-777 -> 777)
START_TEST(test_negate_negative) {
  int sign_minus = (int)((unsigned int)1 << 31);
  dec_decimal value = {{777, 0, 0, sign_minus}};
  dec_decimal result;

  int status = dec_negate(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 777);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
  ck_assert_int_eq(result.bits[3], 0);  // Минус должен исчезнуть
}
END_TEST

// Тест 3: Инверсия чистого нуля (0 -> -0 или 0, оба варианта допустимы по
// знаку, но мантисса строго 0)
START_TEST(test_negate_zero) {
  dec_decimal value = {{0, 0, 0, 0}};
  dec_decimal result;

  int status = dec_negate(value, &result);

  ck_assert_int_eq(status, 0);
  ck_assert_int_eq(result.bits[0], 0);
  ck_assert_int_eq(result.bits[1], 0);
  ck_assert_int_eq(result.bits[2], 0);
}
END_TEST

// Тест 4: Защита от передачи NULL
START_TEST(test_negate_null) {
  dec_decimal value = {{42, 0, 0, 0}};

  int status = dec_negate(value, NULL);

  ck_assert_int_eq(status, 1);  // 1 — ошибка вычисления
}
END_TEST

// Функция сборки сьюта negate
Suite *get_negate_suite() {
  Suite *s = suite_create("negate");
  TCase *tc = tcase_create("core");

  tcase_add_test(tc, test_negate_positive);
  tcase_add_test(tc, test_negate_negative);
  tcase_add_test(tc, test_negate_zero);
  tcase_add_test(tc, test_negate_null);

  suite_add_tcase(s, tc);
  return s;
}

// ============================================================================
// ГЛАВНЫЙ ЗАПУСК
// ============================================================================
int main() {
  printf("^^^^^^^^^^^^^^^^^^^^^^^\n");
  printf("DEC_DECIMAL PROJECT TESTS\n");
  printf("^^^^^^^^^^^^^^^^^^^^^^^\n\n");

  printf("\n=======================\n");
  printf("АРИФМЕТИЧЕСКИЕ ОПЕРАТОРЫ\n");
  printf("=======================\n");

  run_test(get_add_suite(), "dec_add");
  run_test(get_sub_suite(), "dec_sub");
  run_test(get_mul_suite(), "dec_mul");
  run_test(get_div_suite(), "dec_div");

  printf("\n=======================\n");
  printf("ОПЕРАТОРЫ СРАВНЕНИЯ\n");
  printf("=======================\n");

  run_test(get_is_equal_suite(), "dec_is_equal");
  run_test(get_is_less_suite(), "dec_is_less");
  run_test(get_is_greater_suite(), "dec_is_greater");
  run_test(get_is_greater_or_equal_suite(), "dec_is_greater_or_equal");
  run_test(get_is_less_or_equal_suite(), "dec_is_less_or_equal");
  run_test(get_is_not_equal_suite(), "dec_is_not_equal");

  printf("=======================\n");
  printf("ПРЕОБРАЗОВАТЕЛИ\n");
  printf("=======================\n");

  run_test(get_from_int_to_decimal_suite(), "dec_from_int_to_decimal");
  run_test(get_from_float_to_decimal_suite(), "dec_from_float_to_decimal");
  run_test(get_from_decimal_to_int_suite(), "dec_from_decimal_to_int");
  run_test(get_from_decimal_to_float_suite(), "dec_from_decimal_to_float");

  printf("=======================\n");
  printf("ДРУГИЕ\n");
  printf("=======================\n");

  run_test(get_floor_suite(), "dec_floor");
  run_test(get_round_suite(), "dec_round");
  run_test(get_truncate_suite(), "dec_truncate");
  run_test(get_negate_suite(), "dec_negate");

  printf("\n");
  printf("\033[1;31mFAILED: %d\033[0m\n", FAIL);
  printf("\033[1;32mSUCCESSFUL: %d\033[0m\n", SUCCESS);
  printf("ALL SUITES: %d\n\n", COUNTER);

  return (FAIL == 0) ? 0 : 1;
}
