# Decimal

Библиотека для работы с десятичными числами на языке C.
Предоставляет арифметические операции, сравнение, преобразование
типов и округление.

## Представление числа

Тип `dec_decimal` хранит число в массиве из четырёх элементов:

- 96 бит — значение числа;
- оставшиеся 32 бита — информация о знаке и масштабе.

## Возможности

### Арифметические операции

| Функция | Операция |
|---------|----------|
| `dec_add` | Сложение |
| `dec_sub` | Вычитание |
| `dec_mul` | Умножение |
| `dec_div` | Деление |

Функции возвращают код результата: `0` — успех, `1` или `2` —
переполнение, `3` — деление на ноль.

### Сравнение

`dec_is_less`, `dec_is_less_or_equal`, `dec_is_greater`,
`dec_is_greater_or_equal`, `dec_is_equal`, `dec_is_not_equal`.

Функции возвращают `1`, если условие выполнено, и `0` в противном случае.

### Преобразование типов

- `dec_from_int_to_decimal` и `dec_from_decimal_to_int`;
- `dec_from_float_to_decimal` и `dec_from_decimal_to_float`.

### Другие операции

- `dec_floor` — округление в сторону отрицательной бесконечности;
- `dec_round` — округление до ближайшего целого;
- `dec_truncate` — отбрасывание дробной части;
- `dec_negate` — изменение знака.

## Сборка

Для сборки нужны GCC, Make и утилиты `ar` и `ranlib`.

Из корневой директории проекта:

```bash
make -C src
```

В папке `src` будет создана статическая библиотека `dec_decimal.a`.

## Пример использования

Создайте файл `example.c` в корне проекта:

```c
#include <stdio.h>

#include "src/dec_decimal.h"

int main(void) {
    dec_decimal a, b, result;
    int number;

    if (dec_from_int_to_decimal(10, &a) != 0 ||
        dec_from_int_to_decimal(5, &b) != 0 ||
        dec_add(a, b, &result) != 0 ||
        dec_from_decimal_to_int(result, &number) != 0) {
        return 1;
    }

    printf("%d\n", number);
    return 0;
}
```

Соберите и запустите программу:

```bash
gcc -std=c11 example.c src/dec_decimal.a -lm -o example
./example
```

Результат:

```text
15
```

## Тестирование

Для запуска тестов используется библиотека **Check**:

```bash
make -C src test
```

Для генерации HTML-отчёта о покрытии дополнительно нужны `lcov` и
`genhtml`:

```bash
make -C src gcov_report
```

Отчёт будет доступен в `src/report/index.html`.

Makefile содержит настройки для Linux и macOS. В Linux для сборки
тестов также необходимы библиотеки, указанные в Makefile, включая
`subunit`.

## Полезные команды

```bash
make -C src clean       # удалить результаты сборки и отчёт
make -C src clang       # проверить форматирование
make -C src clang-fix   # применить форматирование
```

## Структура проекта

```text
src/
├── makefile
├── dec_decimal.h   # тип и объявления функций
├── dec_decimal.c   # реализация библиотеки
└── unit_tests.c    # модульные тесты
```

## Технологии

C11, Make, Check, gcov, lcov.
