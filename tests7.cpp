#include "parser.h"
#include <iostream>
#include <string>

void runDay7AutoTests() {
    std::cout << "\n--- Автотести INI-парсера (Варіант 3) ---\n";
    auto check = [](const std::string& name, bool ok) {
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    };

    IniDocument doc;
    doc.parse("[db]\nhost = localhost\nport = 5432\nssl = yes\n[app]\nurl = ${db.host}:${db.port}\ntags = web, api, v2\n");
    check("1. Підстановка ${db.host}:${db.port} -> localhost:5432", doc.getString("app.url") == "localhost:5432");
    check("2. getInt('db.port') == 5432", doc.getInt("db.port") == 5432);
    check("3. getBool('db.ssl') == true", doc.getBool("db.ssl") == true);
    check("4. getList('app.tags') розмір 3", doc.getList("app.tags").size() == 3);

    bool missingThrew = false;
    try { (void)doc.getString("db.user"); } catch (const std::runtime_error&) { missingThrew = true; }
    check("5. Відсутній ключ db.user -> виняток", missingThrew);

    bool cycleThrew = false;
    try {
        IniDocument cyc;
        cyc.parse("[s]\na = ${s.b}\nb = ${s.a}\n");
    } catch (const std::runtime_error&) { cycleThrew = true; }
    check("6. Циклічна підстановка a=${s.b}, b=${s.a} -> виняток", cycleThrew);

    IniDocument badType;
    badType.parse("[db]\nport = abc\n");
    auto errs = badType.validateSchema({{"db.port", "int", true, true, 1, 65535}});
    check("7. Схема: port = abc (очікується int) -> порушення з номером рядка", !errs.empty());

    IniDocument dupDoc;
    dupDoc.parse("[db]\nhost = a\nhost = b\n");
    check("8. Дублікат ключа у секції -> попередження", !dupDoc.warnings().empty() && dupDoc.getString("db.host") == "b");

    bool unclosedSec = false;
    try { IniDocument d; d.parse("[broken\na = 1\n"); } catch (const IniParseError&) { unclosedSec = true; }
    check("9. Незакрита секція '[broken' -> IniParseError", unclosedSec);

    bool noEq = false;
    try { IniDocument d; d.parse("[s]\ninvalid_line\n"); } catch (const IniParseError&) { noEq = true; }
    check("10. Рядок без '=' -> IniParseError", noEq);

    IniDocument multi;
    multi.parse("[s]\ntext = Привіт, \\\nсвіте!\n");
    check("11. Багаторядкове значення через '\\' з кирилицею", multi.getString("s.text") == "Привіт, світе!");

    bool unclosedSub = false;
    try { IniDocument d; d.parse("[s]\na = ${unclosed\n"); } catch (const IniParseError&) { unclosedSub = true; }
    check("12. Незакрита підстановка '${unclosed' -> IniParseError", unclosedSub);
}
