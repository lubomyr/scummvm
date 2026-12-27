# Universe (Amiga, дискетна версія): заголовок сцени

Блок сцени розпаковується за адресою `$78000`. Усі числа big-endian.
«Зсув» = від початку нестиснутих даних сцени, що йдуть одразу за цим RNC-блоком.
«Адреса» = абсолютна, `$78000 + позиція в блоці`. 0 = немає.

Впевненість: **К** = видно в коді, що це робить; **П** = припущення за використанням.

| Поле | Тип | Призначення | |
|---|---|---|---|
| `$00` | long, зсув | Палітра: 16 сталих кольорів + 200 рядків змін | К |
| `$04` | long, зсув | Додатковий RNC-блок, розпаковується в `$58A80`; вміст не розібрано | П |
| `$08` | long, зсув | Спрайти сцени (`SP`), номери кадрів починаються зі 111 | К |
| `$0C` | long, зсув | Фон (RNC) або плитки 16x16 | К |
| `$10` | long, зсув | Маски плиток, 32 байти на плитку | К |
| `$14` | long, зсув | Мапа плиток, 0 = звичайний фон | К |
| `$18` | long, адреса | Список об'єктів: номер, x, y, адреса підпрограми (10 байтів) | К |
| `$1C` | long, адреса | Таблиця адрес описів об'єктів | К |
| `$20` | word | Початковий екран | К |
| `$22`, `$24` | word | Розмір вікна: 40 байтів x 200 рядків | К |
| `$26`, `$28` | word | Розмір сцени в пікселях | К |
| `$2A`, `$2C` | word | Прокрутка x, y | К |
| `$2E` | word | Прапорці | П |
| `$30` | word | Функція рушія для підготовки фону (зсув у таблиці API) | К |
| `$32` | long, адреса | Список додаткових функцій ініціалізації | К |
| `$36` | long, адреса | Ділянки фону, які треба віддзеркалити | К |
| `$3A` | word | Функція рушія для виходу зі сцени | К |
| `$3C` | long, адреса | Підпрограми виходів; у багатоекранних сценах - таблиця екранів по 44 байти | К |
| `$40` | long, адреса | Зони виходів: x1, y1, x2, y2, напрямок (10 байтів) | К |
| `$44`-`$4A` | 4 word | Перспектива: центр x, y, відстань, зміщення | К/П |
| `$4C` | long, адреса | Активні зони під курсором (x, y, ширина, висота, ...) | К |
| `$50` | long, адреса | Тексти сцени (RNC), 4 мови поспіль | К |
| `$54` | word | Номер тексту з описом сцени | К |
| `$56` | long, адреса | Записи дій із зонами, 42 байти | К/П |
| `$5A` | long, адреса | Точки входу: x, y, глибина, напрямок, підпрограма (12 байтів) | К |
| `$5E` | long, адреса | Прямокутники, що змінюють прапорець героя (8 байтів) | П |
| `$62` | long, адреса | Діалоги | П |
| `$66` | long, адреса | Тригери: зона на екрані + діапазон положення | К/П |
| `$6A` | long, адреса | Розміри текстів чотирьох мов | К |
| `$6E` | long, адреса | Підпрограма збереження стану сцени | П |
| `$72` | long, адреса | Підпрограма відновлення стану сцени | П |

## Background animations (header field `$04`)

The RNC block is unpacked to `$58a80`, and addresses in it are absolute. Found in the routine at `$1502`.

- List of 14-byte entries, ends with a zero long: address of the animation (long), frames per picture, counter, pause left, random mask and addend for the pause after the last picture (words).
- Animation: number of pictures, current picture (words), then for each picture the position of its data (long), counted from the end of these positions.
- Picture: strips that are 16 pixels wide, until a negative word: x in bytes, y, height, bit planes that are present (words), then the lines of each plane. Planes that are missing keep their contents, so a picture only holds the difference from the last one.
- Scene 6 hides its animation by moving the address from `$58a80` to the free long at `$58a92`.
