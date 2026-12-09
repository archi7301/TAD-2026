#pragma once

#include <cstddef>

// Ключевые слова
#define LEX_SUMMON  'm'
#define LEX_LORE    'o'
#define LEX_SPELL   'f'
#define LEX_RITUAL  'r'
#define LEX_OPEN    '{'
#define LEX_CLOSE   '}'
#define LEX_RUNE    'c'
#define LEX_FLUX    'v'
#define LEX_CHANT   'w'
#define LEX_LISTEN  'j'
#define LEX_WHEN    'q'
#define LEX_THEN    'h'
#define LEX_ELSE    'e'
#define LEX_CYCLE   'y'
#define LEX_UNTIL   'u'
#define LEX_OCTET   't'
#define LEX_TRUTH   't'
#define LEX_YES     'l'
#define LEX_NO      'l'
#define LEX_FUSE    '|'
#define LEX_MASK    '&'
#define LEX_FLIP    '~'

// Разделители и операции
#define LEX_SEMICOLON           ';'
#define LEX_COMMA               ','
#define LEX_LEFTHESIS           '('
#define LEX_RIGHTHESIS          ')'
#define LEX_COLON               ':'
#define LEX_EQUALS              '='
#define LEX_PLUS                '+'
#define LEX_MINUS               '-'
#define LEX_STAR                '*'
#define LEX_LEFT_ANGLE_BRACKET  '<'
#define LEX_RIGHT_ANGLE_BRACKET '>'
#define LEX_RIGHT_ARROW         'a'     // ->
#define LEX_LEFT_ARROW          'g'     // <-
#define LEX_TILDE_ARROW         'p'     // ~>
#define LEX_EQUAL               'E'     // ==
#define LEX_NOT_EQUAL           'N'     // !=

// Идентификаторы и литералы
#define LEX_ID          'i'
#define LEX_INT_LITERAL 'l'
#define LEX_STR_LITERAL 's'

namespace LT    // таблица лексем (ТЛ)
{
    constexpr int  LT_TI_NULLIDX = -1;
    constexpr char ATTR_NONE = 0;
    constexpr char ATTR_OCTET = 'o';
    constexpr char ATTR_TRUTH = 'b';

    struct Entry
    {
        char lexema = 0;
        char attr = ATTR_NONE;      // Для 't' различает octet и truth.
        int sn = 0;
        int pos = 0;
        int idxTI = LT_TI_NULLIDX;  // Индекс в таблице идентификаторов.
    };

    struct LexTable // экземпляр ТЛ
    {
        Entry* table = nullptr;
        std::size_t size = 0;
        std::size_t capacity = 0;
    };

    LexTable Create(std::size_t reserve_size = 512);
    void Add(LexTable& lex_table, const Entry& entry);
    void Free(LexTable& lex_table);
    const Entry& GetEntry(const LexTable& lex_table, int n);
}
