#include "stdadx.h"
#include "Error.h"

#include <cstdio>

namespace Error
{
    static const Entry errors[] =
    {
        ERROR_ENTRY(0, "Недопустимый код ошибки!"),
        ERROR_ENTRY(1, "Не указан обязательный параметр -in!"),
        ERROR_ENTRY(2, "Невозможно открыть входной файл!"),
        ERROR_ENTRY(3, "Невозможно создать или записать файл протокола!"),
        ERROR_ENTRY(4, "Невозможно создать выходной файл!"),
        ERROR_ENTRY(5, "Неизвестный параметр командной строки!"),
        ERROR_ENTRY(6, "Превышена длина параметра командной строки!"),
        ERROR_ENTRY(7, "Входной файл, выходной файл и протокол должны быть разными!"),
        ERROR_ENTRY(8, "Ошибка чтения входного файла!"),

        ERROR_ENTRY(100, "Недопустимый символ в исходном тексте!"),
        ERROR_ENTRY(101, "Не закрыт строковый литерал!"),
        ERROR_ENTRY(102, "Лексема не распознана!"),
        ERROR_ENTRY(103, "Превышена длина идентификатора!"),
        ERROR_ENTRY(104, "Превышена длина строкового литерала!"),

        ERROR_ENTRY(200, "Неверная структура программы!"),
        ERROR_ENTRY(201, "Ошибка в заголовке функции!"),
        ERROR_ENTRY(202, "Ошибка в заголовке процедуры!"),
        ERROR_ENTRY(203, "Ошибка в списке параметров!"),
        ERROR_ENTRY(204, "Ошибка в выражении!"),
        ERROR_ENTRY(205, "Ошибка в инструкции!"),
        ERROR_ENTRY(206, "Ошибка в конструкции cycle ... until!"),
        ERROR_ENTRY(207, "Ошибка в конструкции when ... then ... else!"),
        ERROR_ENTRY(208, "Ошибка в списке аргументов!"),

        ERROR_ENTRY(300, "Отсутствует точка входа main!"),
        ERROR_ENTRY(301, "Обнаружено более одной точки входа main!"),
        ERROR_ENTRY(302, "Повторное объявление идентификатора!"),
        ERROR_ENTRY(303, "Необъявленный идентификатор!"),
        ERROR_ENTRY(304, "Блок вызывается до своего объявления!"),
        ERROR_ENTRY(305, "Функция библиотеки используется без директивы summon lore!"),
        ERROR_ENTRY(306, "Переопределение имени функции библиотеки!"),
        ERROR_ENTRY(307, "Типы операндов не соответствуют операции!"),
        ERROR_ENTRY(308, "Тип выражения не соответствует типу данных!"),
        ERROR_ENTRY(309, "Неверное число или типы аргументов!"),
        ERROR_ENTRY(310, "Тип результата не соответствует объявленному!"),
        ERROR_ENTRY(311, "Присваивание неизменяемому значению!"),
        ERROR_ENTRY(312, "Условие должно иметь тип truth!"),
        ERROR_ENTRY(313, "Ветви when имеют разные типы!"),
        ERROR_ENTRY(314, "Вызов процедуры в выражении!"),
        ERROR_ENTRY(315, "Значение литерала превышает 255!"),
        ERROR_ENTRY(316, "Ошибка в конвейере: функция не подходит!"),
        ERROR_ENTRY(317, "Вызов процедуры main недопустим!"),

        ERROR_ENTRY(400, "Неверный формат файла байт-кода!"),
        ERROR_ENTRY(401, "Неизвестная команда байт-кода!"),
        ERROR_ENTRY(402, "Переполнение стека виртуальной машины!"),
        ERROR_ENTRY(403, "Недопустимый адрес перехода или вызова!"),
        ERROR_ENTRY(404, "Недопустимая операция со стеком или ячейкой кадра!"),
        ERROR_ENTRY(405, "Неверный ввод для listen: ожидалось число 0–255 или yes/no по типу переменной!"),
        ERROR_ENTRY(406, "Ошибка вывода или чтения системного времени!")
    };

    Entry geterror(int id)
    {
        const int count = sizeof(errors) / sizeof(errors[0]);

        for (int i = 0; i < count; ++i)
        {
            if (errors[i].id == id)
                return errors[i];
        }

        return errors[0];
    }

    Entry geterrorin(int id, int line, int col)
    {
        Entry error = geterror(id);
        error.inext.line = line;
        error.inext.col = col;
        return error;
    }

    std::string ToString(const Entry& error)
    {
        char text[ERROR_MAXSIZE_MESSAGE + 128];

        if (error.inext.line != -1 && error.inext.col != -1)
        {
            std::snprintf(text, sizeof(text), "Ошибка %d: %s, строка %d, позиция %d",
                error.id, error.message, error.inext.line, error.inext.col);
        }
        else
        {
            std::snprintf(text, sizeof(text), "Ошибка %d: %s", error.id, error.message);
        }

        return text;
    }
}
