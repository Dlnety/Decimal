CC = gcc
CFLAGS = -Wall -Werror -Wextra -std=c11
GCOV_FLAGS = -fprofile-arcs -ftest-coverage -O0

# Автоопределение операционной системы для флагов Check
OS := $(shell uname -s)
ifeq ($(OS), Linux)
    TEST_FLAGS = -lcheck -lm -lrt -lpthread -lsubunit
else ifeq ($(OS), Darwin) # macOS
    TEST_FLAGS = -lcheck -lm -lpthread
endif

SRC = dec_decimal.c
OBJ = $(SRC:.c=.o)
LIB = dec_decimal.a

.PHONY: all test clean clang clang-fix gcov_report

all: $(LIB)

# Сборка статической библиотеки
$(LIB): $(OBJ)
	ar rcs $(LIB) $(OBJ)
	ranlib $(LIB)

# Шаблон компиляции объектных файлов библиотеки
%.o: %.c dec_decimal.h
	$(CC) $(CFLAGS) -c $< -o $@

# Обычные тесты
test: $(LIB) unit_tests.o
	$(CC) $(CFLAGS) unit_tests.o $(LIB) $(TEST_FLAGS) -o test_exec
	./test_exec

unit_tests.o: unit_tests.c dec_decimal.h
	$(CC) $(CFLAGS) -c $< -o $@

# Генерация отчета покрытия GCOV
gcov_report: clean
	$(CC) $(CFLAGS) $(GCOV_FLAGS) -c $(SRC)
	ar rcs $(LIB) $(OBJ)
	ranlib $(LIB)
	$(CC) $(CFLAGS) $(GCOV_FLAGS) unit_tests.c $(LIB) $(TEST_FLAGS) -o gcov_exec
	./gcov_exec
	lcov -t "dec_decimal_report" -o dec_decimal_report.info -c -d .
	lcov --remove dec_decimal_report.info '*/unit_tests.c' '/usr/*' '*include/*' -o dec_decimal_report.info --ignore-errors unused
	genhtml -o report dec_decimal_report.info --ignore-errors unused

clean:
	rm -f *.o *.a *.gcno *.gcda *.info test_exec gcov_exec
	rm -rf report

clang:
	clang-format -n *.c *.h

clang-fix:
	clang-format -i *.c *.h