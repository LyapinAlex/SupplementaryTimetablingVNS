# Публикация файлов для v1.0.0

## Как дополнить существующий релиз на GitHub

1. Откройте папку `dist\v1.0.0` в корне проекта. В ней должно быть **16 файлов**. Старые пробные колёса версии `0.1.0` из родительской папки для публикации не подходят.
2. Откройте [страницу v1.0.0](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/tag/v1.0.0) под учётной записью с правами записи. Нажмите значок карандаша **Edit release**.
3. Оставьте существующие тег `v1.0.0`, заголовок и текст. Вставьте содержимое [notes-v1.0.0.md](notes-v1.0.0.md) после вводного абзаца, перед `## Main features`. Если раздел `## Windows and Linux downloads` или `## Windows x64 downloads` уже есть, замените только этот раздел.
4. Перетащите в область вложений все 16 файлов из `dist\v1.0.0`. Дождитесь окончания загрузки. Если такое имя уже есть, сначала сверьте контрольные суммы файлов.
5. Нажмите **Update release**. Проверьте раздел **Assets**, ссылки на три ZIP в описании и установку из скачанного архива в новой папке. GitHub дополнительно показывает автоматически созданные архивы тега.

[Инструкция GitHub по редактированию релиза](https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository#editing-a-release). Загружать файлы можно без нового коммита, тега или релиза.

| Вложение | Назначение |
| --- | --- |
| `school_timetable-1.0.0-windows-x64.zip` | Основной архив для Windows x64 на Intel и AMD. Внутри шесть колёс, скрипт, примеры, настройки и инструкция. |
| `school_timetable-1.0.0-linux-x86_64.zip` | Основной архив для Linux x86_64 на Intel и AMD с glibc от 2.17. Внутри шесть колёс, скрипт, примеры, настройки и инструкция. |
| 12 колёс `.whl`, по шесть `win_amd64` и `manylinux_2_17_x86_64` | Установка одной библиотеки для конкретной версии CPython без примеров и `main.py`. |
| `school_timetable-1.0.0-source.zip` | Исходники с исправлениями сборки и генератором демо. Архивы экспериментальных результатов остаются в репозитории. |
| `SHA256SUMS.txt` | SHA-256 для проверки 15 файлов. |

## Проверка загрузки

В PowerShell из папки с загруженными файлами сравните хеш с соответствующей строкой в `SHA256SUMS.txt`.

```powershell
Get-FileHash .\school_timetable-1.0.0-windows-x64.zip -Algorithm SHA256
```

Извлеките ZIP для Windows в отдельную папку, откройте в ней PowerShell и создайте чистое окружение для проверки.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
.\.venv\Scripts\python.exe -c "from school_timetable import _core; print(_core.__file__)"
.\.venv\Scripts\python.exe main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/demo
```

В Linux x86_64 распакуйте `school_timetable-1.0.0-linux-x86_64.zip` в отдельную папку. Выполните в ней команды ниже с обычным CPython 3.10–3.15. Окружение должно поддерживать `venv` и pip.

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/demo
```

Успешная проверка выводит `status=ok` и создаёт `results/demo/solution.json`. Если библиотека уже установлена в другом окружении, запускайте программу тем же интерпретатором, которым установили колесо. Подробнее о запуске и дополнительных зависимостях см. [WINDOWS.md](WINDOWS.md) и [LINUX.md](LINUX.md).

## Как пересобрать файлы

В корне проекта выполните команды ниже для стандартных интерпретаторов CPython x64 с pip и установленным компилятором C++17. Пример использует Windows Python Launcher. Если вы используете отдельные виртуальные окружения, вместо `py "-$version"` укажите полный путь к нужному `python.exe` с оператором вызова `&`. Для скрипта упаковки нужен Python 3.11 или новее.

```powershell
foreach ($version in '3.10','3.11','3.12','3.13','3.14','3.15') {
    py "-$version" -m pip wheel --no-deps --wheel-dir dist/v1.0.0 .
    if ($LASTEXITCODE) { throw "Ошибка сборки Python $version" }
}
py -3.12 release/package_windows.py
```

Скрипт создаёт архивы для Windows и исходников. Linux-колёса собираются отдельно.

### Linux x86_64

В комплекте 1.0.0 использованы Zig 0.14.1 с целью `x86_64-linux-gnu.2.17`, C++17, pybind11 3.1.0 и заголовки обычного CPython 3.10–3.15 из python-build-standalone. Все шесть колёс прошли `auditwheel show` и проверку установки в Debian 12 под QEMU.

Для повторной упаковки положите шесть проверенных колёс с меткой `manylinux_2_17_x86_64` в `dist/v1.0.0`. Убедитесь с помощью `auditwheel show`, что каждое колесо совместимо с целевой платформой. Команда `python3 release/package_linux.py` из корня проекта проверит метки и формат ELF, затем соберёт ZIP. Скрипту нужен Python 3.11 или новее. Он использует уже собранные колёса.

Оба скрипта обновляют общий файл контрольных сумм. Перед публикацией проверьте установку из каждого архива для всех версий Python. После изменения исходников заново соберите все колёса, чтобы они соответствовали архиву.

## Что произойдёт с репозиторием

Редактирование GitHub Release не меняет `main` или тег. Поэтому автоматические архивы **Source code** будут содержать старые настройки сборки и в них по-прежнему не будет `demo/demo_generator.cpp` и `demo/demo_generator.hpp`. Исправленная версия доступна отдельным вложением `school_timetable-1.0.0-source.zip`.

Если позже решите опубликовать исправления в ветке, проверьте `git status --short` и включите в коммит оба файла из `demo/`, а также обновлённые настройки, документацию и файлы из `release/`. Каталоги `dist/`, `build/` и `tmp/` остаются локальными. Публикация в `main` отдельным коммитом сохраняет существующий тег и историю.
