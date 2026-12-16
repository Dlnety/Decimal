#include "dec_decimal.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  unsigned int bits[6];  // 192 бита под огромную мантиссу без знака
  int scale;
  int sign;
} dec_big_decimal;

static void dec_to_big(dec_decimal src, dec_big_decimal *dst) {
  for (int i = 0; i < 3; i++) dst->bits[i] = (unsigned int)src.bits[i];
  for (int i = 3; i < 6; i++) dst->bits[i] = 0;
  dst->scale = (src.bits[3] >> 16) & 0xFF;
  dst->sign = (src.bits[3] & (1U << 31)) ? 1 : 0;
}  // расширение до 192 бит

static void dec_big_mul10(dec_big_decimal *num) {
  unsigned long long overflow = 0;
  for (int i = 0; i < 6; i++) {
    unsigned long long cur = (unsigned long long)num->bits[i] * 10 + overflow;
    num->bits[i] = (unsigned int)(cur & 0xFFFFFFFF);
    overflow = cur >> 32;
  }
  num->scale++;
}  // умножение расширенного числа на 10

static int dec_big_div10(dec_big_decimal *num) {
  unsigned long long remainder = 0;
  for (int i = 5; i >= 0; i--) {
    unsigned long long cur = (remainder << 32) + num->bits[i];
    num->bits[i] = (unsigned int)(cur / 10);
    remainder = cur % 10;
  }
  num->scale--;
  return (int)remainder;
}  // деление расширенного числа на 10

static int dec_big_is_zero(dec_big_decimal num) {
  int zero = 1;
  for (int i = 0; i < 6; i++)
    if (num.bits[i] != 0) zero = 0;
  return zero;
}  // проверка на нули

static int dec_big_cmp_mantissa(dec_big_decimal a, dec_big_decimal b) {
  int return_status = 0;
  int flag = 0;

  for (int i = 5; i >= 0 && !flag; i--) {
    if (a.bits[i] > b.bits[i]) {
      return_status = 1;
      flag = 1;
    } else if (a.bits[i] < b.bits[i]) {
      return_status = -1;
      flag = 1;
    }
  }

  return return_status;
}  // cравнение мантисс (1: a > b, -1: a < b, 0: a == b)

static void dec_big_shift_left(dec_big_decimal *num) {
  unsigned int carry = 0;
  for (int i = 0; i < 6; i++) {
    unsigned int next_carry = (num->bits[i] >> 31) & 1;
    num->bits[i] = (num->bits[i] << 1) | carry;
    carry = next_carry;
  }
}  // умножение на 2

static void dec_big_add_mantissa(dec_big_decimal a, dec_big_decimal b,
                                 dec_big_decimal *res) {
  unsigned long long carry = 0;
  for (int i = 0; i < 6; i++) {
    unsigned long long sum = (unsigned long long)a.bits[i] + b.bits[i] + carry;
    res->bits[i] = (unsigned int)(sum & 0xFFFFFFFF);
    carry = sum >> 32;
  }
}  // побитовое сложение 2 мантисс

static void dec_big_sub_mantissa(dec_big_decimal a, dec_big_decimal b,
                                 dec_big_decimal *res) {
  long long borrow = 0;
  for (int i = 0; i < 6; i++) {
    long long diff = (long long)a.bits[i] - b.bits[i] - borrow;
    if (diff < 0) {
      diff += 4294967296LL;
      borrow = 1;
    } else {
      borrow = 0;
    }
    res->bits[i] = (unsigned int)diff;
  }
}  // побитовое вычитание

static void dec_big_div_mantissa(dec_big_decimal dividend,
                                 dec_big_decimal divisor, dec_big_decimal *res,
                                 dec_big_decimal *rest) {
  for (int i = 0; i < 6; i++) {
    res->bits[i] = 0;
    rest->bits[i] = 0;
  }
  for (int i = 191; i >= 0; i--) {
    dec_big_shift_left(rest);
    int cell = i / 32;
    int bit_pos = i % 32;
    rest->bits[0] |= (dividend.bits[cell] >> bit_pos) & 1;
    dec_big_shift_left(res);
    if (dec_big_cmp_mantissa(*rest, divisor) >= 0) {
      dec_big_decimal temp;
      dec_big_sub_mantissa(*rest, divisor, &temp);
      *rest = temp;
      res->bits[0] |= 1;
    }
  }
}  // деление расширенных мантисс в столбик

static void dec_big_round_and_pack(dec_big_decimal res, dec_decimal *result,
                                   int *status) {
  int rem = 0;

  while ((res.bits[3] || res.bits[4] || res.bits[5] || res.scale > 28) &&
         res.scale > 0) {
    rem = dec_big_div10(&res);

    if (res.scale > 28 && dec_big_is_zero(res)) {
      res.scale = 0;
    }
  }

  if (res.bits[3] || res.bits[4] || res.bits[5] || res.scale > 28 ||
      res.scale < 0) {
    *status = (res.sign == 1) ? 2 : 1;  // 1 — +inf, 2 — -inf
  } else {
    if (rem > 5 || (rem == 5 && (res.bits[0] & 1))) {
      dec_big_decimal one_big = {{1, 0, 0, 0, 0, 0}, res.scale, res.sign};
      dec_big_decimal temp;
      dec_big_add_mantissa(res, one_big, &temp);
      res = temp;
    }

    if (res.bits[3] || res.bits[4] || res.bits[5]) {
      *status = (res.sign == 1) ? 2 : 1;
    } else {
      result->bits[0] = (int)res.bits[0];
      result->bits[1] = (int)res.bits[1];
      result->bits[2] = (int)res.bits[2];

      if (dec_big_is_zero(res)) {
        result->bits[3] = 0;
      } else {
        result->bits[3] = (res.sign << 31) | (res.scale << 16);
      }
    }
  }
}  // банковское округление

int dec_add(dec_decimal value_1, dec_decimal value_2, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    result->bits[0] = result->bits[1] = result->bits[2] = result->bits[3] = 0;

    dec_big_decimal a, b, res;
    dec_to_big(value_1, &a);
    dec_to_big(value_2, &b);

    while (a.scale < b.scale && a.scale < 28) dec_big_mul10(&a);
    while (b.scale < a.scale && b.scale < 28) dec_big_mul10(&b);
    res.scale = a.scale;
    for (int i = 0; i < 6; i++) res.bits[i] = 0;

    if (a.sign == b.sign) {
      dec_big_add_mantissa(a, b, &res);
      res.sign = a.sign;
    } else {
      int cmp = dec_big_cmp_mantissa(a, b);
      if (cmp >= 0) {
        dec_big_sub_mantissa(a, b, &res);
        res.sign = a.sign;
      } else {
        dec_big_sub_mantissa(b, a, &res);
        res.sign = b.sign;
      }
    }

    dec_big_round_and_pack(res, result, &return_status);
  }

  return return_status;
}  // сложение

int dec_sub(dec_decimal value_1, dec_decimal value_2, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    // Зануляем результат от старого мусора
    result->bits[0] = result->bits[1] = result->bits[2] = result->bits[3] = 0;

    // Делаем махинацию со знаком второго числа: инвертируем его 31-й бит
    // Выражение A - B превращается в A + (-B)
    dec_decimal inverted_value_2 = value_2;
    inverted_value_2.bits[3] ^= (1U << 31);

    return_status = dec_add(value_1, inverted_value_2, result);
  }

  return return_status;
}  // вычитание

int dec_mul(dec_decimal value_1, dec_decimal value_2, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    result->bits[0] = result->bits[1] = result->bits[2] = result->bits[3] = 0;

    dec_big_decimal a, b, res;
    dec_to_big(value_1, &a);
    dec_to_big(value_2, &b);

    res.scale = a.scale + b.scale;
    res.sign = a.sign ^ b.sign;
    for (int i = 0; i < 6; i++) res.bits[i] = 0;

    for (int i = 0; i < 96; i++) {
      int cell = i / 32;
      int bit_pos = i % 32;

      if ((b.bits[cell] >> bit_pos) & 1) {
        dec_big_add_mantissa(res, a, &res);
      }
      dec_big_shift_left(&a);
    }

    dec_big_round_and_pack(res, result, &return_status);
  }

  return return_status;
}  // умножение

int dec_div(dec_decimal value_1, dec_decimal value_2, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  } else {
    dec_big_decimal a, b, res, rest;
    dec_to_big(value_1, &a);
    dec_to_big(value_2, &b);

    if (dec_big_is_zero(b)) {
      return_status = 3;
    } else {
      result->bits[0] = result->bits[1] = result->bits[2] = result->bits[3] = 0;
      res.scale = a.scale - b.scale;
      res.sign = a.sign ^ b.sign;

      dec_big_decimal final_res = {{0}, res.scale, res.sign};

      dec_big_div_mantissa(a, b, &res, &rest);
      dec_big_add_mantissa(final_res, res, &final_res);

      while (!dec_big_is_zero(rest) && final_res.scale < 30) {
        dec_big_mul10(&rest);
        dec_big_mul10(&final_res);
        dec_big_div_mantissa(rest, b, &res, &rest);
        dec_big_add_mantissa(final_res, res, &final_res);
      }
      dec_big_round_and_pack(final_res, result, &return_status);
    }
  }
  return return_status;
}  // деление

int dec_is_less(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  dec_big_decimal a, b;
  dec_to_big(value_1, &a);
  dec_to_big(value_2, &b);

  if (dec_big_is_zero(a) && dec_big_is_zero(b)) {
    return_status = 0;
  } else if (a.sign != b.sign) {
    if (a.sign == 1) {
      return_status = 1;
    }
  } else {
    while (a.scale < b.scale && a.scale < 28) dec_big_mul10(&a);
    while (b.scale < a.scale && b.scale < 28) dec_big_mul10(&b);
    int cmp = dec_big_cmp_mantissa(a, b);
    if (a.sign == 1) {
      if (cmp == 1) {
        return_status = 1;
      }
    } else {
      if (cmp == -1) {
        return_status = 1;
      }
    }
  }

  return return_status;
}  // меньше

int dec_is_less_or_equal(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  if (dec_is_less(value_1, value_2) || dec_is_equal(value_1, value_2)) {
    return_status = 1;
  }

  return return_status;
}  // меньше или равно

int dec_is_greater(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  dec_big_decimal a, b;
  dec_to_big(value_1, &a);
  dec_to_big(value_2, &b);

  if (dec_big_is_zero(a) && dec_big_is_zero(b)) {
    return_status = 0;
  } else if (a.sign != b.sign) {
    if (a.sign == 0) {
      return_status = 1;
    }
  } else {
    while (a.scale < b.scale && a.scale < 28) dec_big_mul10(&a);
    while (b.scale < a.scale && b.scale < 28) dec_big_mul10(&b);
    int cmp = dec_big_cmp_mantissa(a, b);
    if (a.sign == 0) {
      if (cmp == 1) {
        return_status = 1;
      }
    } else {
      if (cmp == -1) {
        return_status = 1;
      }
    }
  }

  return return_status;
}  // больше

int dec_is_greater_or_equal(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  if (dec_is_greater(value_1, value_2) || dec_is_equal(value_1, value_2)) {
    return_status = 1;
  }

  return return_status;
}  // больше или равно

int dec_is_equal(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  dec_big_decimal a, b;
  dec_to_big(value_1, &a);
  dec_to_big(value_2, &b);

  if (dec_big_is_zero(a) && dec_big_is_zero(b)) {
    return_status = 1;
  } else if (a.sign != b.sign) {
    return_status = 0;
  } else {
    // Выравниваем масштабы по точке
    while (a.scale < b.scale && a.scale < 28) dec_big_mul10(&a);
    while (b.scale < a.scale && b.scale < 28) dec_big_mul10(&b);

    int is_same = 1;
    for (int i = 0; i < 6; i++) {
      if (a.bits[i] != b.bits[i]) {
        is_same = 0;
      }
    }

    if (is_same) {
      return_status = 1;
    }
  }

  return return_status;
}  // равно

int dec_is_not_equal(dec_decimal value_1, dec_decimal value_2) {
  int return_status = 0;

  if (dec_is_equal(value_1, value_2) == 0) {
    return_status = 1;
  }

  return return_status;
}  // не равно

int dec_from_int_to_decimal(int src, dec_decimal *dst) {
  int return_status = 0;

  if (dst == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    int sign_bit = 0;
    if (src < 0) {
      // Безопасный сдвиг в 31-й бит
      sign_bit = (int)((unsigned int)1 << 31);
    }

    unsigned int unsigned_value = abs(src);

    dst->bits[0] = (int)unsigned_value;
    dst->bits[1] = 0;
    dst->bits[2] = 0;
    dst->bits[3] = sign_bit;
  }

  return return_status;
}  // Из int

int dec_from_float_to_decimal(float src, dec_decimal *dst) {
  int return_status = 0;

  if (dst == NULL || isnan(src) || isinf(src) ||
      fabsf(src) > 7.9228162514264337593543950335e+28f) {
    return_status = 1;
  }

  if (!return_status) {
    dst->bits[0] = 0;
    dst->bits[1] = 0;
    dst->bits[2] = 0;
    dst->bits[3] = 0;

    float absolute_value = fabsf(src);

    if (absolute_value == 0.0f) {
      return_status = 0;
    } else if (absolute_value < 1e-28f) {
      return_status = 1;
    } else {
      int sign_bit = 0;
      if (src < 0) {
        sign_bit = (int)((unsigned int)1 << 31);
      }

      char buf[30];
      sprintf(buf, "%.6e", absolute_value);

      double mantissa = 0;
      int exp = 0;
      sscanf(buf, "%8lfe%d", &mantissa, &exp);

      int final_mantissa = (int)round(mantissa * 1000000);
      int scale = 6 - exp;

      dst->bits[0] = final_mantissa;
      dst->bits[3] = sign_bit | (scale << 16);
    }
  }

  return return_status;
}  // Из float

int dec_from_decimal_to_int(dec_decimal src, int *dst) {
  int return_status = 0;

  dec_decimal truncated;
  dec_truncate(src, &truncated);

  if (truncated.bits[1] != 0 || truncated.bits[2] != 0 || dst == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    unsigned int raw_value = (unsigned int)truncated.bits[0];
    int sign = (truncated.bits[3] & (1U << 31)) ? 1 : 0;

    if (sign == 0 && raw_value > (unsigned int)INT_MAX) {
      return_status = 1;
    } else if (sign == 1 && raw_value > (unsigned int)INT_MIN) {
      return_status = 1;
    }

    if (!return_status) {
      if (sign == 1) {
        *dst = -(int)raw_value;
      } else {
        *dst = (int)raw_value;
      }
    }
  }

  return return_status;
}  // В int

int dec_from_decimal_to_float(dec_decimal src, float *dst) {
  int return_status = 0;

  if (dst == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    *dst = 0.0f;
    double temp_mantissa =
        (double)((unsigned int)src.bits[0]) +
        (double)((unsigned int)src.bits[1]) * 4294967296.0 +           // 2^32
        (double)((unsigned int)src.bits[2]) * 18446744073709551616.0;  // 2^64

    int scale = (src.bits[3] >> 16) & 0xFF;

    for (int i = 0; i < scale; i++) {
      temp_mantissa /= 10.0;
    }
    int sign = (src.bits[3] & (1U << 31)) ? 1 : 0;
    if (sign == 1) {
      temp_mantissa = -temp_mantissa;
    }

    *dst = (float)temp_mantissa;
  }

  return return_status;
}  // В float

int dec_floor(dec_decimal value, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    dec_truncate(value, result);

    int scale = (value.bits[3] >> 16) & 0xFF;
    int sign = (value.bits[3] & (1U << 31)) ? 1 : 0;
    int is_equal = 1;

    for (int i = 0; i < 4 && scale > 0 && sign == 1; i++) {
      if (value.bits[i] != result->bits[i]) {
        is_equal = 0;
      }
    }

    if (!is_equal) {
      dec_decimal one = {{1, 0, 0, 0}};
      dec_decimal temp_result;

      dec_sub(*result, one, &temp_result);
      *result = temp_result;
    }
  }

  return return_status;
}  // Округляет указан Decimal число до ближайшего целого числа в сторону
   // отрицательной бесконечности.

int dec_round(dec_decimal value, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    dec_truncate(value, result);

    int sign = (value.bits[3] & (1U << 31)) ? 1 : 0;
    dec_decimal fraction;
    dec_sub(value, *result, &fraction);

    fraction.bits[3] &= ~(1U << 31);

    dec_decimal double_fraction;
    dec_add(fraction, fraction, &double_fraction);

    dec_decimal one = {{1, 0, 0, 0}};
    dec_decimal truncated_double_fraction;
    dec_truncate(double_fraction, &truncated_double_fraction);

    if (truncated_double_fraction.bits[0] > 0) {
      dec_decimal temp_result;
      if (sign == 1) {
        dec_sub(*result, one, &temp_result);
      } else {
        dec_add(*result, one, &temp_result);
      }
      *result = temp_result;
    }
  }
  return return_status;
}  // Округляет Decimal до ближайшего целого числа.

int dec_truncate(dec_decimal value, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    int scale = (value.bits[3] >> 16) & 0xFF;
    int sign_bit = value.bits[3] & (1U << 31);

    dec_decimal tmp = value;

    for (int i = 0; i < scale; i++) {
      unsigned long long remainder = 0;

      for (int j = 2; j >= 0; j--) {
        // Сдвигаем остаток в старший разряд и добавляем текущую ячейку
        unsigned long long current =
            (remainder << 32) + (unsigned int)tmp.bits[j];
        tmp.bits[j] = (int)(current / 10);
        remainder = current % 10;  // Новый остаток летит в следующую ячейку
      }
    }

    result->bits[0] = tmp.bits[0];
    result->bits[1] = tmp.bits[1];
    result->bits[2] = tmp.bits[2];
    result->bits[3] = sign_bit;
  }

  return return_status;
}  // Возвращает целые цифры указанного Decimal числа; любые дробные цифры
   // отбрасываются, включая конечные нули.

int dec_negate(dec_decimal value, dec_decimal *result) {
  int return_status = 0;

  if (result == NULL) {
    return_status = 1;
  }

  if (!return_status) {
    *result = value;
    result->bits[3] ^= (1U << 31);
  }

  return return_status;
}  // Возвращает результат умножения указанного Decimal на -1.