#ifndef DEC_DECIMAL_H
#define DEC_DECIMAL_H

typedef struct {
  int bits[4];  // 96 бит под число + 32 бита под знак и коэффициент масштаба
} dec_decimal;

int dec_add(dec_decimal value_1, dec_decimal value_2,
            dec_decimal *result);  // сложение
int dec_sub(dec_decimal value_1, dec_decimal value_2,
            dec_decimal *result);  // вычитание
int dec_mul(dec_decimal value_1, dec_decimal value_2,
            dec_decimal *result);  // умножение
int dec_div(dec_decimal value_1, dec_decimal value_2,
            dec_decimal *result);  // деление

/*
0 — OK;
1 — число слишком велико или равно бесконечности;
2 — число слишком мало или равно отрицательной бесконечности;
3 — деление на 0.
*/

int dec_is_less(dec_decimal value_1, dec_decimal value_2);  // меньше
int dec_is_less_or_equal(dec_decimal value_1,
                         dec_decimal value_2);  // меньше или равно
int dec_is_greater(dec_decimal value_1, dec_decimal value_2);  // больше
int dec_is_greater_or_equal(dec_decimal value_1,
                            dec_decimal value_2);  // больше или равно
int dec_is_equal(dec_decimal value_1, dec_decimal value_2);      // равно
int dec_is_not_equal(dec_decimal value_1, dec_decimal value_2);  // не равно

/*
0 — FALSE;
1 — TRUE.
*/

int dec_from_int_to_decimal(int src, dec_decimal *dst);      // Из int
int dec_from_float_to_decimal(float src, dec_decimal *dst);  // Из float
int dec_from_decimal_to_int(dec_decimal src, int *dst);      // В int
int dec_from_decimal_to_float(dec_decimal src, float *dst);  // В float

/*
0 — OK;
1 — ошибка конвертации.
*/

int dec_floor(dec_decimal value,
              dec_decimal *result);  // Округляет указанное Decimal число до
                                     // ближайшего целого числа в сторону
                                     // отрицательной бесконечности.
int dec_round(
    dec_decimal value,
    dec_decimal *result);  // Округляет Decimal до ближайшего целого числа.
int dec_truncate(dec_decimal value,
                 dec_decimal *result);  // Возвращает целые цифры указанного
                                        // Decimal числа; любые дробные цифры
                                        // отбрасываются, включая конечные нули.
int dec_negate(dec_decimal value,
               dec_decimal *result);  // Возвращает результат умножения
                                      // указанного Decimal на -1.

/*
0 — OK;
1 — ошибка вычисления.
*/

#endif