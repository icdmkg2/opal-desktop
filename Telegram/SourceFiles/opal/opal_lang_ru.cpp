/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
// Russian strings for Opal's own UI, keyed by the English text.
// Keys must match the literals wrapped in Opal::Tr() exactly.
#include "opal/opal_lang.h"

namespace Opal::details {

void FillRussian(QHash<QString, QString> &map) {
	map.reserve(819);
	map.insert(
		u"Chat code, hidden chats"_q,
		u"Код чата, скрытые чаты"_q);
	map.insert(
		u"Chat code, hidden chats, system authentication"_q,
		u"Код чата, скрытые чаты, системная аутентификация"_q);
	map.insert(
		u"Unlock with system authentication"_q,
		u"Разблокировка через системную аутентификацию"_q);
	map.insert(
		u"System authentication"_q,
		u"Системная аутентификация"_q);
	map.insert(
		u"Add Ctrl, Alt, Shift or Super to the key."_q,
		u"Добавьте к клавише Ctrl, Alt, Shift или Super."_q);
	map.insert(
		u"Search Opal Preferences"_q,
		u"Поиск в настройках Opal"_q);
	map.insert(
		u"No matching Opal settings"_q,
		u"Подходящие настройки не найдены"_q);
	map.insert(
		u"Chat list and tabs"_q,
		u"Список чатов и вкладки"_q);
	map.insert(
		u"Show quick chat tabs"_q,
		u"Показывать вкладки быстрых чатов"_q);
	map.insert(
		u"Hide stories above chats"_q,
		u"Скрыть истории над чатами"_q);
	map.insert(
		u"quick chats tabs navigation hide"_q,
		u"quick chats tabs navigation hide быстрые чаты вкладки"_q);
	map.insert(
		u"stories story chat list top"_q,
		u"stories story chat list top истории сторис"_q);
	map.insert(
		u"The status line is the \"online\", \"typing\" or member count under the name."_q,
		u"Строка статуса под именем показывает, кто в сети, кто печатает, или число участников."_q);
	map.insert(
		u"Privacy and safety"_q,
		u"Конфиденциальность и безопасность"_q);
	map.insert(
		u"App and backups"_q,
		u"Приложение и резервные копии"_q);
	map.insert(
		u"Chat layout"_q,
		u"Вид чатов"_q);
	map.insert(
		u"Folders, tabs, chat header"_q,
		u"Папки, вкладки, заголовок чата"_q);
	map.insert(
		u"Organize chats into folders and adjust the chat list and header."_q,
		u"Разложите чаты по папкам и настройте список и заголовок чатов."_q);
	map.insert(
		u"Ads, filters, keyword alerts, kept messages"_q,
		u"Реклама, фильтры, оповещения, история"_q);
	map.insert(
		u"IDs, admin shortcuts, translation"_q,
		u"Идентификаторы, инструменты админа, перевод"_q);
	map.insert(
		u" (in use)"_q,
		u" (занято)"_q);
	map.insert(
		u" and, like it, is licensed under the "_q,
		u" и, как и он, распространяется по лицензии "_q);
	map.insert(
		u" message selected"_q,
		u" message selected сообщение выбрано"_q);
	map.insert(
		u" toggle opal on off"_q,
		u" toggle opal on off переключить вкл выкл"_q);
	map.insert(
		u" · HTML or JSON"_q,
		u" · HTML или JSON"_q);
	map.insert(
		u"%1 applied. Restore previous brings your old look back."_q,
		u"Тема «%1» применена. «Вернуть прежнюю» восстановит старый вид."_q);
	map.insert(
		u"%1 chats"_q,
		u"Чатов: %1"_q);
	map.insert(
		u"%1 h %2 min"_q,
		u"%1 ч %2 мин"_q);
	map.insert(
		u"%1 h ago"_q,
		u"%1 ч назад"_q);
	map.insert(
		u"%1 mentions"_q,
		u"Упоминаний: %1"_q);
	map.insert(
		u"%1 min"_q,
		u"%1 мин"_q);
	map.insert(
		u"%1 min ago"_q,
		u"%1 мин назад"_q);
	map.insert(
		u"%1 now sees your read receipts, typing and story views, even with ghost mode on."_q,
		u"%1 теперь видит ваши отметки о прочтении, набор текста и просмотры историй, даже при включённом режиме призрака."_q);
	map.insert(
		u"%1 selected"_q,
		u"Выбрано: %1"_q);
	map.insert(
		u"%1 selected messages"_q,
		u"Выбрано сообщений: %1"_q);
	map.insert(
		u"%1 unread"_q,
		u"Непрочитанных: %1"_q);
	map.insert(
		u"(no text)"_q,
		u"(без текста)"_q);
	map.insert(
		u", from %1 to %2"_q,
		u", с %1 по %2"_q);
	map.insert(
		u"1 chat"_q,
		u"1 чат"_q);
	map.insert(
		u"1 mention"_q,
		u"1 упоминание"_q);
	map.insert(
		u"1 selected message"_q,
		u"1 выбранное сообщение"_q);
	map.insert(
		u"A backup file holds your Opal preferences, colors, lists and, if you choose, the vault. Lock it with a password to encrypt it."_q,
		u"Файл резервной копии хранит ваши настройки Opal, цвета, списки и, по желанию, хранилище. Защитите его паролем, чтобы зашифровать."_q);
	map.insert(
		u"A command palette, chat tabs and text snippets."_q,
		u"Палитра команд, вкладки чатов и текстовые сниппеты."_q);
	map.insert(
		u"A misclick no longer sends. Cancelling a voice message discards the recording."_q,
		u"Случайное нажатие больше не отправляет. Отмена голосового сообщения удаляет запись."_q);
	map.insert(
		u"ACCENT COLOR"_q,
		u"ЦВЕТ АКЦЕНТА"_q);
	map.insert(
		u"AMOLED black"_q,
		u"Чёрный AMOLED"_q);
	map.insert(
		u"Accent"_q,
		u"Акцент"_q);
	map.insert(
		u"Act on selected messages"_q,
		u"Действия с выбранными сообщениями"_q);
	map.insert(
		u"Add"_q,
		u"Добавить"_q);
	map.insert(
		u"Add Ctrl, Alt, Shift or Win to the key."_q,
		u"Добавьте к клавише Ctrl, Alt, Shift или Win."_q);
	map.insert(
		u"Add comma after mention"_q,
		u"Запятая после упоминания"_q);
	map.insert(
		u"Add pack"_q,
		u"Добавить набор"_q);
	map.insert(
		u"Add to folder"_q,
		u"Добавить в папку"_q);
	map.insert(
		u"Add to folder..."_q,
		u"Добавить в папку..."_q);
	map.insert(
		u"Added"_q,
		u"Добавлено"_q);
	map.insert(
		u"Added %1 to %2."_q,
		u"%1 добавлено в %2."_q);
	map.insert(
		u"Admin shortcuts"_q,
		u"Ярлыки администратора"_q);
	map.insert(
		u"Album ID"_q,
		u"ID альбома"_q);
	map.insert(
		u"All channels"_q,
		u"Все каналы"_q);
	map.insert(
		u"All groups"_q,
		u"Все группы"_q);
	map.insert(
		u"All media saved to %1."_q,
		u"Все медиа сохранены в %1."_q);
	map.insert(
		u"All preferences"_q,
		u"Все настройки"_q);
	map.insert(
		u"Already bookmarked."_q,
		u"Уже в закладках."_q);
	map.insert(
		u"Already in the vault."_q,
		u"Уже в хранилище."_q);
	map.insert(
		u"Always appear offline"_q,
		u"Всегда быть не в сети"_q);
	map.insert(
		u"Always translate this chat"_q,
		u"Всегда переводить этот чат"_q);
	map.insert(
		u"Amber"_q,
		u"Янтарь"_q);
	map.insert(
		u"An interface that feels light, modern and personal."_q,
		u"Лёгкий, современный и персональный интерфейс."_q);
	map.insert(
		u"Animated aurora"_q,
		u"Анимированная аврора"_q);
	map.insert(
		u"App icon"_q,
		u"Значок приложения"_q);
	map.insert(
		u"App icon, colors, icon pack, font"_q,
		u"Значок приложения, цвета, набор значков, шрифт"_q);
	map.insert(
		u"Appearance"_q,
		u"Оформление"_q);
	map.insert(
		u"Archive"_q,
		u"В архив"_q);
	map.insert(
		u"Archived chats"_q,
		u"Архивированные чаты"_q);
	map.insert(
		u"Ask before sending"_q,
		u"Спрашивать перед отправкой"_q);
	map.insert(
		u"Aurora"_q,
		u"Аврора"_q);
	map.insert(
		u"Automatic backups"_q,
		u"Автоматические копии"_q);
	map.insert(
		u"Avatar corners"_q,
		u"Углы аватаров"_q);
	map.insert(
		u"Back"_q,
		u"Назад"_q);
	map.insert(
		u"Back up now"_q,
		u"Создать копию сейчас"_q);
	map.insert(
		u"Back up on a schedule without being asked each time. Your backup password is kept on this PC, protected by your user account. Backups stay end-to-end encrypted, and the cloud keeps your 10 latest."_q,
		u"Создавать резервные копии по расписанию, не спрашивая каждый раз. Пароль резервной копии хранится на этом ПК и защищён вашей учётной записью. Копии остаются зашифрованными сквозным шифрованием, а облако хранит 10 последних."_q);
	map.insert(
		u"Back up to the cloud"_q,
		u"Сохранить в облако"_q);
	map.insert(
		u"Backed up to the cloud."_q,
		u"Копия сохранена в облако."_q);
	map.insert(
		u"Backup"_q,
		u"Резервная копия"_q);
	map.insert(
		u"Backup files"_q,
		u"Файлы резервных копий"_q);
	map.insert(
		u"Backup password"_q,
		u"Пароль резервной копии"_q);
	map.insert(
		u"Backup restored from the cloud."_q,
		u"Резервная копия восстановлена из облака."_q);
	map.insert(
		u"Backup restored."_q,
		u"Резервная копия восстановлена."_q);
	map.insert(
		u"Backup saved, locked with your password."_q,
		u"Резервная копия сохранена и защищена паролем."_q);
	map.insert(
		u"Backup saved."_q,
		u"Резервная копия сохранена."_q);
	map.insert(
		u"Backup schedule"_q,
		u"Расписание резервных копий"_q);
	map.insert(
		u"Base packs"_q,
		u"Основные наборы"_q);
	map.insert(
		u"Blue accent, frosted panels and crisp bubbles."_q,
		u"Синий акцент, матовые панели и чёткие пузыри."_q);
	map.insert(
		u"Blur"_q,
		u"Размытие"_q);
	map.insert(
		u"Blur when another app is focused"_q,
		u"Размывать, когда активно другое приложение"_q);
	map.insert(
		u"Blur when unfocused"_q,
		u"Размытие без фокуса"_q);
	map.insert(
		u"Blur, frosted panels, aurora, snow"_q,
		u"Размытие, матовые панели, аврора, снег"_q);
	map.insert(
		u"Bookmark"_q,
		u"Закладка"_q);
	map.insert(
		u"Bookmark removed."_q,
		u"Закладка удалена."_q);
	map.insert(
		u"Bookmarked %1."_q,
		u"Добавлено в закладки: %1."_q);
	map.insert(
		u"Bookmarked. Find it in the main menu."_q,
		u"В закладках. Они находятся в главном меню."_q);
	map.insert(
		u"Bookmarks"_q,
		u"Закладки"_q);
	map.insert(
		u"Bookmarks and folder presets"_q,
		u"Закладки и шаблоны папок"_q);
	map.insert(
		u"Bot"_q,
		u"Бот"_q);
	map.insert(
		u"Bot commands button"_q,
		u"Кнопка команд бота"_q);
	map.insert(
		u"Bots"_q,
		u"Боты"_q);
	map.insert(
		u"Bubble corners"_q,
		u"Углы пузырей"_q);
	map.insert(
		u"Bubbles"_q,
		u"Пузыри"_q);
	map.insert(
		u"Bubbles, replies, reactions, stickers"_q,
		u"Пузыри, ответы, реакции, стикеры"_q);
	map.insert(
		u"Built in"_q,
		u"Встроенные"_q);
	map.insert(
		u"Calculator"_q,
		u"Калькулятор"_q);
	map.insert(
		u"Calls"_q,
		u"Звонки"_q);
	map.insert(
		u"Center title"_q,
		u"Заголовок по центру"_q);
	map.insert(
		u"Change chat code"_q,
		u"Изменить код чата"_q);
	map.insert(
		u"Channel"_q,
		u"Канал"_q);
	map.insert(
		u"Channels"_q,
		u"Каналы"_q);
	map.insert(
		u"Chat"_q,
		u"Чат"_q);
	map.insert(
		u"Chat ID"_q,
		u"ID чата"_q);
	map.insert(
		u"Chat code"_q,
		u"Код чата"_q);
	map.insert(
		u"Chat code, hidden chats, Windows Hello"_q,
		u"Код чата, скрытые чаты, Windows Hello"_q);
	map.insert(
		u"Chat header"_q,
		u"Шапка чата"_q);
	map.insert(
		u"Chat hidden. Find it in the main menu under Hidden chats."_q,
		u"Чат скрыт. Он находится в главном меню, в разделе «Скрытые чаты»."_q);
	map.insert(
		u"Chat is back in the list."_q,
		u"Чат снова в списке."_q);
	map.insert(
		u"Chat list"_q,
		u"Список чатов"_q);
	map.insert(
		u"Chat locked. It asks for your chat code to open."_q,
		u"Чат заблокирован. Для открытия нужен код чата."_q);
	map.insert(
		u"Chat stats"_q,
		u"Статистика чата"_q);
	map.insert(
		u"Chat tabs"_q,
		u"Вкладки чатов"_q);
	map.insert(
		u"Chat unlocked."_q,
		u"Чат разблокирован."_q);
	map.insert(
		u"Chats"_q,
		u"Чаты"_q);
	map.insert(
		u"Chats in another language get a Translate bar. Its menu has Always translate this chat. Needs Translate entire chats on, in Chat settings. When Telegram refuses (no Premium), the text is translated by Google Translate instead, so it goes to Google."_q,
		u"В чатах на другом языке появляется панель перевода. В её меню есть «Всегда переводить этот чат». Нужна включённая опция «Переводить чаты целиком» в настройках чатов. Если Telegram отказывает (нет Premium), текст переводит Google Переводчик, поэтому он отправляется в Google."_q);
	map.insert(
		u"Chats with bots"_q,
		u"Чаты с ботами"_q);
	map.insert(
		u"Chats you get notifications from"_q,
		u"Чаты, от которых приходят уведомления"_q);
	map.insert(
		u"Check automatically"_q,
		u"Проверять автоматически"_q);
	map.insert(
		u"Check for updates"_q,
		u"Проверить обновления"_q);
	map.insert(
		u"Checking for updates..."_q,
		u"Проверка обновлений..."_q);
	map.insert(
		u"Choose an icon pack folder"_q,
		u"Выберите папку набора значков"_q);
	map.insert(
		u"Choose what the right-click menu and the message field offer."_q,
		u"Выберите, что предлагают контекстное меню и поле ввода."_q);
	map.insert(
		u"Classic"_q,
		u"Классика"_q);
	map.insert(
		u"Clean links"_q,
		u"Чистые ссылки"_q);
	map.insert(
		u"Clear"_q,
		u"Очистить"_q);
	map.insert(
		u"Clear kept messages"_q,
		u"Очистить сохранённые сообщения"_q);
	map.insert(
		u"Click Tab style to cycle through the styles."_q,
		u"Нажимайте «Стиль вкладок», чтобы переключать стили."_q);
	map.insert(
		u"Click to cycle the speed voice and round messages, and videos in the media viewer, start at. Right-click a sticker to save it as PNG; a chat's three-dot menu downloads all its media."_q,
		u"Нажимайте, чтобы выбрать начальную скорость голосовых и видеосообщений, а также видео в просмотрщике. Нажмите на стикер правой кнопкой, чтобы сохранить его как PNG; меню «три точки» в чате скачивает все его медиа."_q);
	map.insert(
		u"Click to show"_q,
		u"Нажмите, чтобы показать"_q);
	map.insert(
		u"Cloud backup"_q,
		u"Облачная копия"_q);
	map.insert(
		u"Cloud backup unlinked."_q,
		u"Облачные копии отвязаны."_q);
	map.insert(
		u"Code"_q,
		u"Код"_q);
	map.insert(
		u"Collecting the chat's media…"_q,
		u"Сбор медиа чата…"_q);
	map.insert(
		u"Colored replies"_q,
		u"Цветные ответы"_q);
	map.insert(
		u"Colors"_q,
		u"Цвета"_q);
	map.insert(
		u"Colors and themes"_q,
		u"Цвета и темы"_q);
	map.insert(
		u"Command palette"_q,
		u"Палитра команд"_q);
	map.insert(
		u"Compact density"_q,
		u"Компактный вид"_q);
	map.insert(
		u"Confirm in Telegram: press Sign in in the Opal Cloud bot chat. Only your name and Telegram id are shared; backups stay end-to-end encrypted."_q,
		u"Подтвердите в Telegram: нажмите «Sign in» в чате с ботом Opal Cloud. Передаются только ваше имя и Telegram ID; резервные копии остаются зашифрованными сквозным шифрованием."_q);
	map.insert(
		u"Confirmations, links, snippets, calculator"_q,
		u"Подтверждения, ссылки, сниппеты, калькулятор"_q);
	map.insert(
		u"Contacts"_q,
		u"Контакты"_q);
	map.insert(
		u"Continue"_q,
		u"Продолжить"_q);
	map.insert(
		u"Copied as Markdown."_q,
		u"Скопировано как Markdown."_q);
	map.insert(
		u"Copied."_q,
		u"Скопировано."_q);
	map.insert(
		u"Copy"_q,
		u"Копировать"_q);
	map.insert(
		u"Copy ID"_q,
		u"Копировать ID"_q);
	map.insert(
		u"Copy Message ID"_q,
		u"Копировать ID сообщения"_q);
	map.insert(
		u"Copy as Markdown"_q,
		u"Копировать как Markdown"_q);
	map.insert(
		u"Copy link"_q,
		u"Копировать ссылку"_q);
	map.insert(
		u"Copy message link"_q,
		u"Копировать ссылку на сообщение"_q);
	map.insert(
		u"Copy text"_q,
		u"Копировать текст"_q);
	map.insert(
		u"Coral"_q,
		u"Коралл"_q);
	map.insert(
		u"Corners go from square (0px) to pill-like (24px); 18px is Telegram's own."_q,
		u"Углы — от квадратных (0px) до овальных (24px); 18px — как в Telegram."_q);
	map.insert(
		u"Could not change the folder: "_q,
		u"Не удалось изменить папку: "_q);
	map.insert(
		u"Could not copy the icons."_q,
		u"Не удалось скопировать значки."_q);
	map.insert(
		u"Could not create the pack folder."_q,
		u"Не удалось создать папку набора."_q);
	map.insert(
		u"Could not encrypt the backup."_q,
		u"Не удалось зашифровать резервную копию."_q);
	map.insert(
		u"Could not reach opal.orreinis.me. Check your connection."_q,
		u"Не удалось связаться с opal.orreinis.me. Проверьте подключение."_q);
	map.insert(
		u"Could not reach the update server."_q,
		u"Не удалось связаться с сервером обновлений."_q);
	map.insert(
		u"Could not read this sticker."_q,
		u"Не удалось прочитать этот стикер."_q);
	map.insert(
		u"Could not save the update."_q,
		u"Не удалось сохранить обновление."_q);
	map.insert(
		u"Could not start the installer."_q,
		u"Не удалось запустить установщик."_q);
	map.insert(
		u"Could not write the archive."_q,
		u"Не удалось записать архив."_q);
	map.insert(
		u"Could not write the file."_q,
		u"Не удалось записать файл."_q);
	map.insert(
		u"Couldn't add the folder: "_q,
		u"Не удалось добавить папку: "_q);
	map.insert(
		u"Couldn't encrypt the backup."_q,
		u"Не удалось зашифровать резервную копию."_q);
	map.insert(
		u"Couldn't keep the password safely on this PC."_q,
		u"Не удалось надёжно сохранить пароль на этом ПК."_q);
	map.insert(
		u"Country"_q,
		u"Страна"_q);
	map.insert(
		u"Create a chat code"_q,
		u"Создать код чата"_q);
	map.insert(
		u"Ctrl+K knows about your selection now."_q,
		u"Ctrl+K теперь знает о выделенных сообщениях."_q);
	map.insert(
		u"Currency converter"_q,
		u"Конвертер валют"_q);
	map.insert(
		u"Current code"_q,
		u"Текущий код"_q);
	map.insert(
		u"Custom pack"_q,
		u"Свой набор"_q);
	map.insert(
		u"Custom packs"_q,
		u"Свои наборы"_q);
	map.insert(
		u"Dark from 21:00 to 07:00, times are adjustable."_q,
		u"Тёмная тема с 21:00 до 07:00, время настраивается."_q);
	map.insert(
		u"Date"_q,
		u"Дата"_q);
	map.insert(
		u"Day"_q,
		u"День"_q);
	map.insert(
		u"Day and night mode keep their own colors: switch modes to set the other one. Text on bubbles and the chat list turns light or dark to stay readable."_q,
		u"У дневного и ночного режимов свои цвета: переключите режим, чтобы настроить другой. Текст на пузырях и в списке чатов становится светлым или тёмным, чтобы оставаться читаемым."_q);
	map.insert(
		u"Decide what others can see, and keep what matters to you."_q,
		u"Решайте, что видят другие, и сохраняйте то, что важно вам."_q);
	map.insert(
		u"Deep greens with a calm, low-contrast glass."_q,
		u"Глубокие зелёные тона и спокойное неконтрастное стекло."_q);
	map.insert(
		u"Deep stats"_q,
		u"Подробная статистика"_q);
	map.insert(
		u"Default speeds for voice messages and videos."_q,
		u"Скорость по умолчанию для голосовых сообщений и видео."_q);
	map.insert(
		u"Delete"_q,
		u"Удалить"_q);
	map.insert(
		u"Deleted"_q,
		u"Удалено"_q);
	map.insert(
		u"Deleted account"_q,
		u"Удалённый аккаунт"_q);
	map.insert(
		u"Deleted and edited messages"_q,
		u"Удалённые и изменённые сообщения"_q);
	map.insert(
		u"Deleted message"_q,
		u"Удалённое сообщение"_q);
	map.insert(
		u"Deleted messages stay in the chat, marked \"deleted\"; right-click an edited one for its history. After a restart up to 5000 are kept, unencrypted in Opal's data folder."_q,
		u"Удалённые сообщения остаются в чате с пометкой «удалено»; нажмите правой кнопкой на изменённое, чтобы увидеть его историю. После перезапуска сохраняется до 5000 сообщений, без шифрования, в папке данных Opal."_q);
	map.insert(
		u"Details"_q,
		u"Сведения"_q);
	map.insert(
		u"Details copied to clipboard."_q,
		u"Сведения скопированы в буфер обмена."_q);
	map.insert(
		u"Did you try the new theme?"_q,
		u"Пробовал новую тему?"_q);
	map.insert(
		u"Don't ask again"_q,
		u"Больше не спрашивать"_q);
	map.insert(
		u"Don't mark stories as viewed"_q,
		u"Не отмечать истории просмотренными"_q);
	map.insert(
		u"Don't send read receipts"_q,
		u"Не отправлять отметки о прочтении"_q);
	map.insert(
		u"Don't send typing status"_q,
		u"Не отправлять статус набора текста"_q);
	map.insert(
		u"Download all media"_q,
		u"Скачать все медиа"_q);
	map.insert(
		u"Download all media to…"_q,
		u"Скачать все медиа в…"_q);
	map.insert(
		u"Downloading %1 files and %2 photos…"_q,
		u"Загрузка файлов (%1) и фото (%2)…"_q);
	map.insert(
		u"Downloading..."_q,
		u"Загрузка..."_q);
	map.insert(
		u"Each preset adds a folder that fills itself by Telegram's own rules, on every device."_q,
		u"Каждый шаблон добавляет папку, которая заполняется сама по правилам Telegram на всех устройствах."_q);
	map.insert(
		u"Edit %1 · "_q,
		u"Изменение %1 · "_q);
	map.insert(
		u"Edit history"_q,
		u"История изменений"_q);
	map.insert(
		u"Edit snippets"_q,
		u"Изменить сниппеты"_q);
	map.insert(
		u"Edited"_q,
		u"Изменено"_q);
	map.insert(
		u"Edited, before"_q,
		u"Изменено, раньше"_q);
	map.insert(
		u"Edited, now"_q,
		u"Изменено, сейчас"_q);
	map.insert(
		u"Ember"_q,
		u"Угли"_q);
	map.insert(
		u"Emoji in replies"_q,
		u"Эмодзи в ответах"_q);
	map.insert(
		u"Encrypted backup, sign in with Telegram, news"_q,
		u"Зашифрованные копии, вход через Telegram, новости"_q);
	map.insert(
		u"End-to-end encrypted backups"_q,
		u"Резервные копии со сквозным шифрованием"_q);
	map.insert(
		u"End-to-end encrypted, log in with Telegram."_q,
		u"Сквозное шифрование, вход через Telegram."_q);
	map.insert(
		u"Enter the password this backup was made with."_q,
		u"Введите пароль, с которым была создана эта резервная копия."_q);
	map.insert(
		u"Every %1 days"_q,
		u"Каждые %1 дн."_q);
	map.insert(
		u"Every %1 minutes"_q,
		u"Каждые %1 мин."_q);
	map.insert(
		u"Every %1 seconds"_q,
		u"Каждые %1 сек."_q);
	map.insert(
		u"Every 2 weeks"_q,
		u"Каждые 2 недели"_q);
	map.insert(
		u"Every 3 months"_q,
		u"Каждые 3 месяца"_q);
	map.insert(
		u"Every 6 months"_q,
		u"Каждые 6 месяцев"_q);
	map.insert(
		u"Every chat with unread messages"_q,
		u"Все чаты с непрочитанными сообщениями"_q);
	map.insert(
		u"Every day"_q,
		u"Каждый день"_q);
	map.insert(
		u"Every month"_q,
		u"Каждый месяц"_q);
	map.insert(
		u"Every week"_q,
		u"Каждую неделю"_q);
	map.insert(
		u"Every year"_q,
		u"Каждый год"_q);
	map.insert(
		u"Everything Opal keeps in one file, with a password."_q,
		u"Всё, что хранит Opal, в одном файле с паролем."_q);
	map.insert(
		u"Everything you love about Telegram, plus tools for privacy, speed and style. Here is a quick look."_q,
		u"Всё, что вы любите в Telegram, плюс инструменты для приватности, скорости и стиля. Вот краткий обзор."_q);
	map.insert(
		u"Expand snippets"_q,
		u"Разворачивать сниппеты"_q);
	map.insert(
		u"Export this chat"_q,
		u"Экспортировать этот чат"_q);
	map.insert(
		u"Extra tools for power users, admins and multilingual chats."_q,
		u"Дополнительные инструменты для опытных пользователей, администраторов и многоязычных чатов."_q);
	map.insert(
		u"Falling snow"_q,
		u"Падающий снег"_q);
	map.insert(
		u"Faster everywhere"_q,
		u"Быстрее во всём"_q);
	map.insert(
		u"Fewer misclicks and cleaner links, plus shortcuts for what you type often."_q,
		u"Меньше случайных нажатий и чище ссылки, плюс быстрые вставки часто набираемого текста."_q);
	map.insert(
		u"File ID"_q,
		u"ID файла"_q);
	map.insert(
		u"File name"_q,
		u"Имя файла"_q);
	map.insert(
		u"File size"_q,
		u"Размер файла"_q);
	map.insert(
		u"File type"_q,
		u"Тип файла"_q);
	map.insert(
		u"Files"_q,
		u"Файлы"_q);
	map.insert(
		u"Filter zalgo text"_q,
		u"Фильтровать zalgo-текст"_q);
	map.insert(
		u"Filtered words"_q,
		u"Фильтруемые слова"_q);
	map.insert(
		u"Filters"_q,
		u"Фильтры"_q);
	map.insert(
		u"You’re all set"_q,
		u"Всё готово"_q);
	map.insert(
		u"Folder \""_q,
		u"Папка «"_q);
	map.insert(
		u"Folder presets"_q,
		u"Шаблоны папок"_q);
	map.insert(
		u"Folder tabs"_q,
		u"Вкладки папок"_q);
	map.insert(
		u"Folder tabs, chat header, chat tabs"_q,
		u"Вкладки папок, шапка чата, вкладки чатов"_q);
	map.insert(
		u"Folders"_q,
		u"Папки"_q);
	map.insert(
		u"For streams and screen sharing. Both keys work from any app; the panic key hides every window and locks Opal if you set a local passcode."_q,
		u"Для стримов и демонстрации экрана. Обе клавиши работают из любого приложения; клавиша паники скрывает все окна и блокирует Opal, если задан локальный код-пароль."_q);
	map.insert(
		u"Forest"_q,
		u"Лес"_q);
	map.insert(
		u"Forget all %1 kept deleted messages and edit histories? This can't be undone."_q,
		u"Забыть все сохранённые удалённые сообщения и истории изменений (%1)? Это действие нельзя отменить."_q);
	map.insert(
		u"Forward"_q,
		u"Переслать"_q);
	map.insert(
		u"Forward to..."_q,
		u"Переслать в..."_q);
	map.insert(
		u"Forward, translate, copy or vault from the palette."_q,
		u"Пересылайте, переводите, копируйте или сохраняйте в хранилище из палитры."_q);
	map.insert(
		u"Forwarded from"_q,
		u"Переслано от"_q);
	map.insert(
		u"Fri"_q,
		u"Пт"_q);
	map.insert(
		u"Frosted chat list"_q,
		u"Матовый список чатов"_q);
	map.insert(
		u"Frosted chat list, bars and menus."_q,
		u"Матовые список чатов, полосы и меню."_q);
	map.insert(
		u"Frosted panels"_q,
		u"Матовые панели"_q);
	map.insert(
		u"Frosted panels and bars over your wallpaper."_q,
		u"Матовые панели и полосы поверх ваших обоев."_q);
	map.insert(
		u"Full numbers shows 12,345 views instead of 12.3K. Show spoilers reveals hidden text and media right away."_q,
		u"Полные числа показывают 12 345 просмотров вместо 12.3K. Показ спойлеров сразу раскрывает скрытый текст и медиа."_q);
	map.insert(
		u"Get more done"_q,
		u"Успевайте больше"_q);
	map.insert(
		u"Ghost chats"_q,
		u"Чаты-призраки"_q);
	map.insert(
		u"Ghost in %1"_q,
		u"Призрак в %1"_q);
	map.insert(
		u"Ghost mode"_q,
		u"Режим призрака"_q);
	map.insert(
		u"Ghost mode covers %1 again."_q,
		u"Режим призрака снова действует в %1."_q);
	map.insert(
		u"Ghost mode here…"_q,
		u"Режим призрака здесь…"_q);
	map.insert(
		u"Ghost mode in these chats only. Click one to choose what stays hidden there."_q,
		u"Режим призрака только в этих чатах. Нажмите на чат, чтобы выбрать, что в нём скрывать."_q);
	map.insert(
		u"Ghost mode in this chat"_q,
		u"Режим призрака в этом чате"_q);
	map.insert(
		u"Ghost mode is off in %1."_q,
		u"Режим призрака выключен в %1."_q);
	map.insert(
		u"Ghost mode is on for this chat, so its stories stay stealth. Turn it off from the chat menu."_q,
		u"В этом чате включён режим призрака, поэтому истории смотрятся скрытно. Выключите его в меню чата."_q);
	map.insert(
		u"Ghost mode is on in %1: no read receipts, typing or story views go out here."_q,
		u"Режим призрака включён в %1: отметки о прочтении, набор текста и просмотры историй здесь не отправляются."_q);
	map.insert(
		u"Ghost mode per chat"_q,
		u"Режим призрака для отдельных чатов"_q);
	map.insert(
		u"Ghost mode, kept deleted messages, locked chats."_q,
		u"Режим призрака, сохранение удалённых сообщений, заблокированные чаты."_q);
	map.insert(
		u"Ghost mode, privacy screen, hotkeys"_q,
		u"Режим призрака, экран приватности, горячие клавиши"_q);
	map.insert(
		u"Ghost this chat again"_q,
		u"Снова включить призрака в этом чате"_q);
	map.insert(
		u"Ghost: hide read receipts"_q,
		u"Призрак: скрывать прочтение"_q);
	map.insert(
		u"Ghost: hide typing"_q,
		u"Призрак: скрывать набор текста"_q);
	map.insert(
		u"Ghost: stay offline"_q,
		u"Призрак: всегда не в сети"_q);
	map.insert(
		u"Gift button"_q,
		u"Кнопка подарка"_q);
	map.insert(
		u"Glass"_q,
		u"Стекло"_q);
	map.insert(
		u"Glass and effects"_q,
		u"Стекло и эффекты"_q);
	map.insert(
		u"Glass bars"_q,
		u"Стеклянные полосы"_q);
	map.insert(
		u"Glass effects"_q,
		u"Эффекты стекла"_q);
	map.insert(
		u"Glass panels"_q,
		u"Стеклянные панели"_q);
	map.insert(
		u"Glass tint"_q,
		u"Оттенок стекла"_q);
	map.insert(
		u"Graphite"_q,
		u"Графит"_q);
	map.insert(
		u"Group"_q,
		u"Группа"_q);
	map.insert(
		u"Groups"_q,
		u"Группы"_q);
	map.insert(
		u"Hidden and locked chats"_q,
		u"Скрытые и заблокированные чаты"_q);
	map.insert(
		u"Hidden and locked chats ask for this code. It is kept on this computer only."_q,
		u"Этот код запрашивают скрытые и заблокированные чаты. Он хранится только на этом компьютере."_q);
	map.insert(
		u"Hidden buttons disappear next to the message field. Reopen a chat to apply."_q,
		u"Скрытые кнопки исчезают рядом с полем ввода. Откройте чат заново, чтобы применить."_q);
	map.insert(
		u"Hidden chats"_q,
		u"Скрытые чаты"_q);
	map.insert(
		u"Hide Premium, Stars and Gifts"_q,
		u"Скрыть Premium, Звёзды и Подарки"_q);
	map.insert(
		u"Hide \"All chats\" tab"_q,
		u"Скрыть вкладку «Все чаты»"_q);
	map.insert(
		u"Hide \"edited\" label"_q,
		u"Скрыть пометку «изменено»"_q);
	map.insert(
		u"Hide all reactions"_q,
		u"Скрыть все реакции"_q);
	map.insert(
		u"Hide chat"_q,
		u"Скрыть чат"_q);
	map.insert(
		u"Hide chats from the list or lock them with a code."_q,
		u"Скрывайте чаты из списка или блокируйте их кодом."_q);
	map.insert(
		u"Hide messages with words"_q,
		u"Скрывать сообщения со словами"_q);
	map.insert(
		u"Hide my phone number"_q,
		u"Скрыть мой номер телефона"_q);
	map.insert(
		u"Hide read receipts"_q,
		u"Скрывать отметки о прочтении"_q);
	map.insert(
		u"Hide read receipts, typing and online status."_q,
		u"Скрывать отметки о прочтении, набор текста и статус «в сети»."_q);
	map.insert(
		u"Hide share button"_q,
		u"Скрыть кнопку «Поделиться»"_q);
	map.insert(
		u"Block Telegram ads"_q,
		u"Блокировать рекламу Telegram"_q);
	map.insert(
		u"Hide sponsored results in search, the news feed, channels, "
		"bot chats and videos. Regular channel posts stay visible."_q,
		u"Скрывать рекламу в поиске, ленте новостей, каналах, чатах с ботами и видео. "
		"Обычные публикации каналов остаются видны."_q);
	map.insert(
		u"adblock ad blocker sponsored messages search feed video"_q,
		u"adblock ad blocker sponsored messages search feed video реклама блокировка спонсорские сообщения поиск лента видео"_q);
	map.insert(
		u"Hide status line"_q,
		u"Скрыть строку статуса"_q);
	map.insert(
		u"Hide sticker time"_q,
		u"Скрыть время на стикерах"_q);
	map.insert(
		u"Hide stories"_q,
		u"Скрыть истории"_q);
	map.insert(
		u"Hide typing"_q,
		u"Скрывать набор текста"_q);
	map.insert(
		u"Hide unread counters"_q,
		u"Скрыть счётчики непрочитанных"_q);
	map.insert(
		u"History and alerts"_q,
		u"История и оповещения"_q);
	map.insert(
		u"How messages look: their bubbles, the details under them and what sits around them."_q,
		u"Как выглядят сообщения: их пузыри, сведения под ними и всё вокруг."_q);
	map.insert(
		u"How voice messages and videos start playing."_q,
		u"Как начинают воспроизводиться голосовые сообщения и видео."_q);
	map.insert(
		u"ID copied to clipboard."_q,
		u"ID скопирован в буфер обмена."_q);
	map.insert(
		u"IDs, admin shortcuts, folders, translation"_q,
		u"ID, ярлыки администратора, папки, перевод"_q);
	map.insert(
		u"Icon pack"_q,
		u"Набор значков"_q);
	map.insert(
		u"Icon pack added."_q,
		u"Набор значков добавлен."_q);
	map.insert(
		u"Icon packs"_q,
		u"Наборы значков"_q);
	map.insert(
		u"Icon packs and bubble shapes"_q,
		u"Наборы значков и формы пузырей"_q);
	map.insert(
		u"Icon packs change the icons in menus and settings: Remix Icon (Apache 2.0), Solar by 480 Design (CC BY 4.0). Changing the font restarts Opal. Avatars go from round (100%) to square (0%)."_q,
		u"Наборы значков меняют значки в меню и настройках: Remix Icon (Apache 2.0), Solar от 480 Design (CC BY 4.0). Смена шрифта перезапускает Opal. Аватары — от круглых (100%) до квадратных (0%)."_q);
	map.insert(
		u"Icons only"_q,
		u"Только значки"_q);
	map.insert(
		u"In channels"_q,
		u"В каналах"_q);
	map.insert(
		u"In groups"_q,
		u"В группах"_q);
	map.insert(
		u"In private chats"_q,
		u"В личных чатах"_q);
	map.insert(
		u"Include the vault"_q,
		u"Включить хранилище"_q);
	map.insert(
		u"Include the vault (%1 messages)"_q,
		u"Включить хранилище (сообщений: %1)"_q);
	map.insert(
		u"Incoming bubbles"_q,
		u"Входящие пузыри"_q);
	map.insert(
		u"Inline answers"_q,
		u"Быстрые ответы"_q);
	map.insert(
		u"Inline results"_q,
		u"Быстрые ответы"_q);
	map.insert(
		u"Installing..."_q,
		u"Установка..."_q);
	map.insert(
		u"Interface"_q,
		u"Интерфейс"_q);
	map.insert(
		u"Jump to first message"_q,
		u"Перейти к первому сообщению"_q);
	map.insert(
		u"Keep Opal current and carry your preferences to another computer."_q,
		u"Поддерживайте Opal в актуальном состоянии и переносите настройки на другой компьютер."_q);
	map.insert(
		u"Keep an end-to-end encrypted backup of your Opal settings, themes and vault on opal.orreinis.me. You sign in with Telegram, and only your backup password can open the backups."_q,
		u"Храните зашифрованную сквозным шифрованием копию настроек, тем и хранилища Opal на opal.orreinis.me. Вход через Telegram, а открыть копии можно только вашим паролем."_q);
	map.insert(
		u"Keep an end-to-end encrypted copy of your Opal setup on opal.orreinis.me. You log in with Telegram, and only you can open the backups."_q,
		u"Храните зашифрованную сквозным шифрованием копию настроек Opal на opal.orreinis.me. Вход через Telegram, и открыть копии можете только вы."_q);
	map.insert(
		u"Keep chosen chats behind a code, or out of the list altogether."_q,
		u"Держите выбранные чаты за кодом или вообще уберите их из списка."_q);
	map.insert(
		u"Keep deleted messages"_q,
		u"Сохранять удалённые сообщения"_q);
	map.insert(
		u"Keep edit history"_q,
		u"Сохранять историю изменений"_q);
	map.insert(
		u"Keep it"_q,
		u"Оставить"_q);
	map.insert(
		u"Keep the chats you are working in one click away."_q,
		u"Чаты, с которыми вы работаете, — в одном клике."_q);
	map.insert(
		u"Keep them after a restart"_q,
		u"Сохранять после перезапуска"_q);
	map.insert(
		u"Keep what matters, safely, wherever you are."_q,
		u"Храните важное надёжно, где бы вы ни были."_q);
	map.insert(
		u"Keep what others delete or edit, hear about the words that matter and hide the ones that don't."_q,
		u"Сохраняйте то, что другие удаляют или меняют, узнавайте о важных словах и скрывайте ненужные."_q);
	map.insert(
		u"Kept messages"_q,
		u"Сохранённые сообщения"_q);
	map.insert(
		u"Kept messages, keyword alerts, filters"_q,
		u"Сохранённые сообщения, оповещения по словам, фильтры"_q);
	map.insert(
		u"Kept while Opal runs; they are gone after a restart."_q,
		u"Хранятся, пока Opal запущен; после перезапуска исчезают."_q);
	map.insert(
		u"Keyword alerts"_q,
		u"Оповещения по ключевым словам"_q);
	map.insert(
		u"Keywords"_q,
		u"Ключевые слова"_q);
	map.insert(
		u"Last automatic backup: %1."_q,
		u"Последняя автоматическая копия: %1."_q);
	map.insert(
		u"Last used"_q,
		u"Последняя использованная"_q);
	map.insert(
		u"Later"_q,
		u"Позже"_q);
	map.insert(
		u"Light"_q,
		u"Светлая"_q);
	map.insert(
		u"Lime"_q,
		u"Лайм"_q);
	map.insert(
		u"Link previews off"_q,
		u"Без превью ссылок"_q);
	map.insert(
		u"Link with Telegram"_q,
		u"Привязать к Telegram"_q);
	map.insert(
		u"Link your Telegram account"_q,
		u"Привяжите аккаунт Telegram"_q);
	map.insert(
		u"Linked to %1. Backups are end-to-end encrypted with your backup password before they leave this PC.\n\n"_q,
		u"Привязано к %1. Копии шифруются сквозным шифрованием вашим паролем ещё до того, как покинут этот ПК.\n\n"_q);
	map.insert(
		u"Links"_q,
		u"Ссылки"_q);
	map.insert(
		u"Liquid glass"_q,
		u"Жидкое стекло"_q);
	map.insert(
		u"Liquid glass, your own colors and a live aurora."_q,
		u"Жидкое стекло, свои цвета и живая аврора."_q);
	map.insert(
		u"Load Opal theme"_q,
		u"Загрузить тему Opal"_q);
	map.insert(
		u"Load theme"_q,
		u"Загрузить тему"_q);
	map.insert(
		u"Loading shared themes\u2026"_q,
		u"Загрузка тем\u2026"_q);
	map.insert(
		u"Lock chat"_q,
		u"Заблокировать чат"_q);
	map.insert(
		u"Lock the file with a password"_q,
		u"Защитить файл паролем"_q);
	map.insert(
		u"Locked chats"_q,
		u"Заблокированные чаты"_q);
	map.insert(
		u"Look and feel"_q,
		u"Внешний вид"_q);
	map.insert(
		u"Looks the way you want"_q,
		u"Выглядит так, как вы хотите"_q);
	map.insert(
		u"MESSAGE BUBBLES"_q,
		u"ПУЗЫРИ СООБЩЕНИЙ"_q);
	map.insert(
		u"Make Opal yours: its icon, its colors and the shapes it is drawn with."_q,
		u"Сделайте Opal своим: его значок, цвета и формы."_q);
	map.insert(
		u"Make a folder first in Settings, Folders (shared folders can't take chats from here)."_q,
		u"Сначала создайте папку в Настройках, раздел «Папки» (в общие папки отсюда добавлять чаты нельзя)."_q);
	map.insert(
		u"Manage backups in the browser"_q,
		u"Управлять копиями в браузере"_q);
	map.insert(
		u"Mark as read"_q,
		u"Отметить прочитанным"_q);
	map.insert(
		u"Marked as read:"_q,
		u"Отмечено прочитанным:"_q);
	map.insert(
		u"Marked as unread"_q,
		u"Отмечено непрочитанным"_q);
	map.insert(
		u"Media"_q,
		u"Медиа"_q);
	map.insert(
		u"Media downloads, chat stats, inline answers."_q,
		u"Загрузка медиа, статистика чатов, быстрые ответы."_q);
	map.insert(
		u"Menus and field"_q,
		u"Меню и поле ввода"_q);
	map.insert(
		u"Message"_q,
		u"Сообщение"_q);
	map.insert(
		u"Message ID"_q,
		u"ID сообщения"_q);
	map.insert(
		u"Message ID copied to clipboard."_q,
		u"ID сообщения скопирован в буфер обмена."_q);
	map.insert(
		u"Message details"_q,
		u"Сведения о сообщении"_q);
	map.insert(
		u"Message field"_q,
		u"Поле ввода"_q);
	map.insert(
		u"Message vault"_q,
		u"Хранилище сообщений"_q);
	map.insert(
		u"Messages"_q,
		u"Сообщения"_q);
	map.insert(
		u"Messages with a filtered word hide behind a spoiler; click to read. Zalgo filtering trims the stacked accents that make text spill over messages."_q,
		u"Сообщения с фильтруемым словом скрываются под спойлером; нажмите, чтобы прочитать. Фильтр zalgo убирает нагромождения диакритики, из-за которых текст вылезает за сообщения."_q);
	map.insert(
		u"Messages you read stay unread for the sender. Ghost chats keep ghost mode in chosen chats only: right-click a chat to add it."_q,
		u"Прочитанные вами сообщения остаются непрочитанными для отправителя. Чаты-призраки включают режим призрака только в выбранных чатах: нажмите на чат правой кнопкой, чтобы добавить его."_q);
	map.insert(
		u"Midnight"_q,
		u"Полночь"_q);
	map.insert(
		u"Mon"_q,
		u"Пн"_q);
	map.insert(
		u"Mono"_q,
		u"Моно"_q);
	map.insert(
		u"Most used words"_q,
		u"Частые слова"_q);
	map.insert(
		u"Motion"_q,
		u"Движение"_q);
	map.insert(
		u"Move faster"_q,
		u"Быстрее"_q);
	map.insert(
		u"Moving light behind the chat wallpaper."_q,
		u"Движущийся свет за обоями чата."_q);
	map.insert(
		u"Music"_q,
		u"Музыка"_q);
	map.insert(
		u"Mute"_q,
		u"Отключить звук"_q);
	map.insert(
		u"Mute, archive, read or file many chats at once."_q,
		u"Отключайте звук, архивируйте, читайте или раскладывайте по папкам много чатов сразу."_q);
	map.insert(
		u"Muted"_q,
		u"Звук отключён"_q);
	map.insert(
		u"Never ghost this chat"_q,
		u"Никогда не включать призрака в этом чате"_q);
	map.insert(
		u"Never ghosted: these chats see you even with ghost mode on. Click one to remove it."_q,
		u"Без призрака: эти чаты видят вас даже при включённом режиме призрака. Нажмите на чат, чтобы убрать его."_q);
	map.insert(
		u"New code"_q,
		u"Новый код"_q);
	map.insert(
		u"New versions come from GitHub and install when you agree. Only the request for the latest release is sent."_q,
		u"Новые версии загружаются с GitHub и устанавливаются с вашего согласия. Отправляется только запрос последнего выпуска."_q);
	map.insert(
		u"News from Opal"_q,
		u"Новости Opal"_q);
	map.insert(
		u"Next"_q,
		u"Далее"_q);
	map.insert(
		u"Next (%1)"_q,
		u"Далее (%1)"_q);
	map.insert(
		u"Night"_q,
		u"Ночь"_q);
	map.insert(
		u"Night ends"_q,
		u"Конец ночи"_q);
	map.insert(
		u"Night mode"_q,
		u"Ночной режим"_q);
	map.insert(
		u"Night mode on a schedule"_q,
		u"Ночной режим по расписанию"_q);
	map.insert(
		u"Night starts"_q,
		u"Начало ночи"_q);
	map.insert(
		u"No automatic backup yet."_q,
		u"Автоматических копий пока нет."_q);
	map.insert(
		u"No bookmarks yet. Right-click a message and choose Bookmark to keep it here."_q,
		u"Закладок пока нет. Нажмите правой кнопкой на сообщение и выберите «Закладка», чтобы сохранить его здесь."_q);
	map.insert(
		u"No cloud backups yet."_q,
		u"В облаке пока нет резервных копий."_q);
	map.insert(
		u"No ghost chats yet. Right-click a chat and choose Ghost mode in this chat."_q,
		u"Чатов-призраков пока нет. Нажмите правой кнопкой на чат и выберите «Режим призрака в этом чате»."_q);
	map.insert(
		u"No hidden chats. Right-click a chat and choose Hide chat."_q,
		u"Скрытых чатов нет. Нажмите правой кнопкой на чат и выберите «Скрыть чат»."_q);
	map.insert(
		u"No icons found. A pack is a folder of SVG files named like the desktop icons, for example menu_copy.svg."_q,
		u"Значки не найдены. Набор — это папка SVG-файлов с именами как у значков приложения, например menu_copy.svg."_q);
	map.insert(
		u"No kept message has this text."_q,
		u"Нет сохранённых сообщений с таким текстом."_q);
	map.insert(
		u"No recurring messages yet. Schedule a message, pick Repeat in the schedule box, and Opal keeps it going."_q,
		u"Повторяющихся сообщений пока нет. Запланируйте сообщение, выберите «Повторять» в окне расписания, и Opal будет отправлять его дальше."_q);
	map.insert(
		u"No results for \u201C"_q,
		u"Нет результатов по запросу \u201C"_q);
	map.insert(
		u"None"_q,
		u"Нет"_q);
	map.insert(
		u"Not now"_q,
		u"Не сейчас"_q);
	map.insert(
		u"Not set"_q,
		u"Не задан"_q);
	map.insert(
		u"Not signed in"_q,
		u"Вход не выполнен"_q);
	map.insert(
		u"Nothing here right now."_q,
		u"Здесь пока пусто."_q);
	map.insert(
		u"Nothing in the vault matches."_q,
		u"В хранилище ничего не найдено."_q);
	map.insert(
		u"Nothing is kept right now."_q,
		u"Сейчас ничего не сохранено."_q);
	map.insert(
		u"Nothing kept yet. Deleted messages and old texts of edited ones are kept from chats Opal has loaded."_q,
		u"Пока ничего не сохранено. Удалённые сообщения и старые версии изменённых сохраняются из чатов, которые Opal загрузил."_q);
	map.insert(
		u"Nothing posted yet."_q,
		u"Пока ничего не опубликовано."_q);
	map.insert(
		u"Nothing to restore yet."_q,
		u"Пока нечего возвращать."_q);
	map.insert(
		u"Notifies with sound when someone writes one of these words, even in muted chats. Whole words, any case: try your name."_q,
		u"Оповещает со звуком, когда кто-то пишет одно из этих слов, даже в чатах без звука. Целые слова, любой регистр: попробуйте своё имя."_q);
	map.insert(
		u"Notify about keywords"_q,
		u"Оповещать о ключевых словах"_q);
	map.insert(
		u"Ocean"_q,
		u"Океан"_q);
	map.insert(
		u"Off"_q,
		u"Выкл"_q);
	map.insert(
		u"On"_q,
		u"Вкл"_q);
	map.insert(
		u"One per line as key = text, with \\n for a line break. Type ;key and a space in any chat to paste it."_q,
		u"По одному на строку в виде ключ = текст, \\n — перенос строки. Наберите ;ключ и пробел в любом чате, чтобы вставить его."_q);
	map.insert(
		u"One word or phrase per line"_q,
		u"По одному слову или фразе на строку"_q);
	map.insert(
		u"One-on-one chats with people"_q,
		u"Личные переписки с людьми"_q);
	map.insert(
		u"Online"_q,
		u"Онлайн"_q);
	map.insert(
		u"Online status can only be hidden for everyone, in Opal settings."_q,
		u"Статус «в сети» можно скрыть только для всех, в настройках Opal."_q);
	map.insert(
		u"Opal %1 is ready. You have %2."_q,
		u"Opal %1 готов. У вас версия %2."_q);
	map.insert(
		u"Opal Cloud is linked to %1."_q,
		u"Opal Cloud привязан к %1."_q);
	map.insert(
		u"Opal Preferences"_q,
		u"Настройки Opal"_q);
	map.insert(
		u"Opal backup (*.opalbackup);;Opal preferences (*.json);;All files (*.*)"_q,
		u"Резервная копия Opal (*.opalbackup);;Настройки Opal (*.json);;Все файлы (*.*)"_q);
	map.insert(
		u"Opal is an unofficial Telegram client with more privacy, speed and style. It works through the "_q,
		u"Opal — неофициальный клиент Telegram: больше приватности, скорости и стиля. Он работает через "_q);
	map.insert(
		u"Opal is built on "_q,
		u"Opal основан на "_q);
	map.insert(
		u"Opal is hidden"_q,
		u"Opal скрыт"_q);
	map.insert(
		u"Opal keeps the next copies of these scheduled, so they are sent even while Opal is closed. Click one to stop it."_q,
		u"Opal держит следующие копии этих сообщений в отложенных, так что они отправятся, даже когда Opal закрыт. Нажмите на сообщение, чтобы остановить его."_q);
	map.insert(
		u"Opal news"_q,
		u"Новости Opal"_q);
	map.insert(
		u"Opal preferences, colors, snippets, bookmarks, folders and ghost chats in one file. Chat lock codes are never included."_q,
		u"Настройки Opal, цвета, сниппеты, закладки, папки и чаты-призраки в одном файле. Коды блокировки чатов никогда не сохраняются."_q);
	map.insert(
		u"Opal theme (*.opaltheme *.json)"_q,
		u"Тема Opal (*.opaltheme *.json)"_q);
	map.insert(
		u"Open %1"_q,
		u"Открыть %1"_q);
	map.insert(
		u"Open a chat first, then split it off to see it next to another."_q,
		u"Сначала откройте чат, затем вынесите его, чтобы видеть рядом с другим."_q);
	map.insert(
		u"Open chat"_q,
		u"Открыть чат"_q);
	map.insert(
		u"Open download page"_q,
		u"Открыть страницу загрузки"_q);
	map.insert(
		u"Open in chat"_q,
		u"Открыть в чате"_q);
	map.insert(
		u"Open in split view"_q,
		u"Открыть в разделённом виде"_q);
	map.insert(
		u"Open the bot again"_q,
		u"Открыть бота снова"_q);
	map.insert(
		u"Original date"_q,
		u"Исходная дата"_q);
	map.insert(
		u"Original sender ID"_q,
		u"ID исходного отправителя"_q);
	map.insert(
		u"Outgoing bubbles"_q,
		u"Исходящие пузыри"_q);
	map.insert(
		u"PNG image (*.png)"_q,
		u"Изображение PNG (*.png)"_q);
	map.insert(
		u"Panel tint"_q,
		u"Оттенок панелей"_q);
	map.insert(
		u"Panic key"_q,
		u"Клавиша паники"_q);
	map.insert(
		u"Panic: hide and lock"_q,
		u"Паника: скрыть и заблокировать"_q);
	map.insert(
		u"Pencil instead of \"edited\""_q,
		u"Карандаш вместо «изменено»"_q);
	map.insert(
		u"Personal"_q,
		u"Личные"_q);
	map.insert(
		u"Photo ID"_q,
		u"ID фото"_q);
	map.insert(
		u"Photos"_q,
		u"Фото"_q);
	map.insert(
		u"Pick accent and bubble colors, share them as a theme."_q,
		u"Выбирайте цвета акцента и пузырей и делитесь ими как темой."_q);
	map.insert(
		u"Pick reads, typing or stories, or exempt a chat."_q,
		u"Выберите прочтение, набор или истории — или сделайте чат исключением."_q);
	map.insert(
		u"Pick your look"_q,
		u"Выберите вид"_q);
	map.insert(
		u"Pin and unpin"_q,
		u"Закрепить и открепить"_q);
	map.insert(
		u"Pin tab"_q,
		u"Закрепить вкладку"_q);
	map.insert(
		u"Unpin tab"_q,
		u"Открепить вкладку"_q);
	map.insert(
		u"Pink blossoms, rounder bubbles, light glass."_q,
		u"Розовые цветы, более круглые пузыри, светлое стекло."_q);
	map.insert(
		u"Playback"_q,
		u"Воспроизведение"_q);
	map.insert(
		u"Playback speed"_q,
		u"Скорость воспроизведения"_q);
	map.insert(
		u"Playback speed, downloads"_q,
		u"Скорость воспроизведения, загрузки"_q);
	map.insert(
		u"Power tools"_q,
		u"Инструменты"_q);
	map.insert(
		u"Power tools built in"_q,
		u"Встроенные инструменты"_q);
	map.insert(
		u"Press Ctrl+K to jump to any chat, action or setting."_q,
		u"Нажмите Ctrl+K, чтобы перейти к любому чату, действию или настройке."_q);
	map.insert(
		u"Press the new key combination. It works from any app. Backspace turns it off."_q,
		u"Нажмите новое сочетание клавиш. Оно работает из любого приложения. Backspace отключает его."_q);
	map.insert(
		u"Preview: %1"_q,
		u"Предпросмотр: %1"_q);
	map.insert(
		u"Privacy"_q,
		u"Приватность"_q);
	map.insert(
		u"Privacy screen"_q,
		u"Экран приватности"_q);
	map.insert(
		u"Privacy, your way"_q,
		u"Приватность по-вашему"_q);
	map.insert(
		u"Private by design"_q,
		u"Приватность по умолчанию"_q);
	map.insert(
		u"Private chat"_q,
		u"Личный чат"_q);
	map.insert(
		u"Pure black (AMOLED)"_q,
		u"Чистый чёрный (AMOLED)"_q);
	map.insert(
		u"Pure black night mode"_q,
		u"Чисто чёрный ночной режим"_q);
	map.insert(
		u"Pure black night mode, switches to night if needed."_q,
		u"Чисто чёрный ночной режим, при необходимости включает ночной."_q);
	map.insert(
		u"Pure black panels and indigo bubbles for OLED screens."_q,
		u"Чёрные панели и индиговые пузыри для OLED-экранов."_q);
	map.insert(
		u"QUICK TOGGLES"_q,
		u"БЫСТРЫЕ ПЕРЕКЛЮЧАТЕЛИ"_q);
	map.insert(
		u"Quiet greys, no tails, minimal glass."_q,
		u"Спокойные серые тона, без хвостиков, минимум стекла."_q);
	map.insert(
		u"RECENT CHATS"_q,
		u"НЕДАВНИЕ ЧАТЫ"_q);
	map.insert(
		u"Reactions"_q,
		u"Реакции"_q);
	map.insert(
		u"Read %1 messages"_q,
		u"Прочитано сообщений: %1"_q);
	map.insert(
		u"Read and type without being seen, and hide Opal the moment someone looks at your screen."_q,
		u"Читайте и печатайте незаметно и мгновенно скрывайте Opal, когда кто-то смотрит на ваш экран."_q);
	map.insert(
		u"Read chat when replying"_q,
		u"Читать чат при ответе"_q);
	map.insert(
		u"Read, type and watch stories without being seen."_q,
		u"Читайте, печатайте и смотрите истории незаметно."_q);
	map.insert(
		u"Reading messages..."_q,
		u"Чтение сообщений..."_q);
	map.insert(
		u"Reading messages... %1"_q,
		u"Чтение сообщений... %1"_q);
	map.insert(
		u"Reads, typing and stories"_q,
		u"Прочтение, набор и истории"_q);
	map.insert(
		u"Recurring messages"_q,
		u"Повторяющиеся сообщения"_q);
	map.insert(
		u"Remind me"_q,
		u"Напомнить"_q);
	map.insert(
		u"Reminder set. It arrives in Saved Messages at "_q,
		u"Напоминание установлено. Оно придёт в Избранное в "_q);
	map.insert(
		u"Remove"_q,
		u"Удалить"_q);
	map.insert(
		u"Remove bookmark"_q,
		u"Убрать закладку"_q);
	map.insert(
		u"Remove bubble tails"_q,
		u"Убрать хвостики пузырей"_q);
	map.insert(
		u"Remove chat lock"_q,
		u"Снять блокировку чата"_q);
	map.insert(
		u"Remove from vault"_q,
		u"Убрать из хранилища"_q);
	map.insert(
		u"Remove the \"%1\" icon pack?"_q,
		u"Удалить набор значков «%1»?"_q);
	map.insert(
		u"Removed from the vault."_q,
		u"Удалено из хранилища."_q);
	map.insert(
		u"Removed messages and earlier edits stay with you."_q,
		u"Удалённые сообщения и прежние версии остаются у вас."_q);
	map.insert(
		u"Removes the Telegram Premium section from Settings."_q,
		u"Убирает раздел Telegram Premium из Настроек."_q);
	map.insert(
		u"Removes utm_ tags, fbclid, gclid and the like. Previews you add by hand are still sent."_q,
		u"Удаляет метки utm_, fbclid, gclid и подобные. Превью, добавленные вручную, всё равно отправляются."_q);
	map.insert(
		u"Repeat"_q,
		u"Повторить"_q);
	map.insert(
		u"Repeat new code"_q,
		u"Повторите новый код"_q);
	map.insert(
		u"Repeat the password"_q,
		u"Повторите пароль"_q);
	map.insert(
		u"Repeat without Premium"_q,
		u"Повтор без Premium"_q);
	map.insert(
		u"Replies"_q,
		u"Ответы"_q);
	map.insert(
		u"Reply"_q,
		u"Ответить"_q);
	map.insert(
		u"Reply background"_q,
		u"Фон ответов"_q);
	map.insert(
		u"Report"_q,
		u"Пожаловаться"_q);
	map.insert(
		u"Reset"_q,
		u"Сбросить"_q);
	map.insert(
		u"Reset Opal preferences"_q,
		u"Сбросить настройки Opal"_q);
	map.insert(
		u"Reset all Opal preferences to their defaults? Telegram settings are not affected."_q,
		u"Сбросить все настройки Opal по умолчанию? Настройки Telegram не затрагиваются."_q);
	map.insert(
		u"Reset colors"_q,
		u"Сбросить цвета"_q);
	map.insert(
		u"Restore Opal backup"_q,
		u"Восстановить резервную копию Opal"_q);
	map.insert(
		u"Restore from a file"_q,
		u"Восстановить из файла"_q);
	map.insert(
		u"Restore from the cloud"_q,
		u"Восстановить из облака"_q);
	map.insert(
		u"Restore previous"_q,
		u"Вернуть прежнюю"_q);
	map.insert(
		u"Right-click a chat to hide it or lock it; both ask for the chat code to open. Notifications still arrive. To lock Opal itself, set a local passcode in Privacy and Security."_q,
		u"Нажмите на чат правой кнопкой, чтобы скрыть или заблокировать его; для открытия нужен код чата. Уведомления продолжают приходить. Чтобы заблокировать сам Opal, задайте локальный код-пароль в разделе «Конфиденциальность»."_q);
	map.insert(
		u"Right-click menu"_q,
		u"Контекстное меню"_q);
	map.insert(
		u"Right-click menu, message field buttons"_q,
		u"Контекстное меню, кнопки поля ввода"_q);
	map.insert(
		u"Rose"_q,
		u"Роза"_q);
	map.insert(
		u"Round"_q,
		u"Круглые"_q);
	map.insert(
		u"SELECTED MESSAGES"_q,
		u"ВЫБРАННЫЕ СООБЩЕНИЯ"_q);
	map.insert(
		u"STEP %1 OF %2"_q,
		u"ШАГ %1 ИЗ %2"_q);
	map.insert(
		u"Sakura"_q,
		u"Сакура"_q);
	map.insert(
		u"Sat"_q,
		u"Сб"_q);
	map.insert(
		u"Save"_q,
		u"Сохранить"_q);
	map.insert(
		u"Save Opal backup"_q,
		u"Сохранить резервную копию Opal"_q);
	map.insert(
		u"Save Opal theme"_q,
		u"Сохранить тему Opal"_q);
	map.insert(
		u"Save a backup"_q,
		u"Сохранить резервную копию"_q);
	map.insert(
		u"Save a backup file"_q,
		u"Сохранить файл резервной копии"_q);
	map.insert(
		u"Save any message to an encrypted copy on this PC."_q,
		u"Сохраняйте любое сообщение в зашифрованную копию на этом ПК."_q);
	map.insert(
		u"Save as PNGs (zip)"_q,
		u"Сохранить как PNG (zip)"_q);
	map.insert(
		u"Save as image"_q,
		u"Сохранить как изображение"_q);
	map.insert(
		u"Save every photo and video from a chat at once."_q,
		u"Сохраняйте все фото и видео из чата разом."_q);
	map.insert(
		u"Save replies you type often and insert them fast."_q,
		u"Сохраняйте часто набираемые ответы и быстро вставляйте их."_q);
	map.insert(
		u"Save stats"_q,
		u"Сохранить статистику"_q);
	map.insert(
		u"Save sticker as PNG"_q,
		u"Сохранить стикер как PNG"_q);
	map.insert(
		u"Save sticker pack"_q,
		u"Сохранить набор стикеров"_q);
	map.insert(
		u"Save to Saved Messages"_q,
		u"Сохранить в Избранное"_q);
	map.insert(
		u"Save to vault"_q,
		u"Сохранить в хранилище"_q);
	map.insert(
		u"Saved %1 of %2 stickers; the rest didn't load."_q,
		u"Сохранено стикеров: %1 из %2; остальные не загрузились."_q);
	map.insert(
		u"Saved %1 stickers."_q,
		u"Сохранено стикеров: %1."_q);
	map.insert(
		u"Saved %1 to the vault."_q,
		u"Сохранено в хранилище: %1."_q);
	map.insert(
		u"Saved Messages"_q,
		u"Избранное"_q);
	map.insert(
		u"Saved on this computer, so they survive a restart."_q,
		u"Хранятся на этом компьютере и переживают перезапуск."_q);
	map.insert(
		u"Saved to Saved Messages."_q,
		u"Сохранено в Избранное."_q);
	map.insert(
		u"Saved to the vault. A copy stays there, encrypted, even if the message is deleted."_q,
		u"Сохранено в хранилище. Зашифрованная копия останется там, даже если сообщение удалят."_q);
	map.insert(
		u"Saving %1 stickers..."_q,
		u"Сохранение стикеров (%1)..."_q);
	map.insert(
		u"Schedule"_q,
		u"Расписание"_q);
	map.insert(
		u"Schedule a text message and pick Repeat. Opal keeps the next copies scheduled on Telegram's servers, so they go out even while it is closed, as long as you open it now and then."_q,
		u"Запланируйте текстовое сообщение и выберите «Повторять». Opal держит следующие копии в отложенных на серверах Telegram, так что они отправятся, даже когда он закрыт, если вы иногда его открываете."_q);
	map.insert(
		u"Scheduled backups use this password. It is kept on this PC, protected by your user account, so they can run without asking. Use the same one as your other backups."_q,
		u"Копии по расписанию используют этот пароль. Он хранится на этом ПК и защищён вашей учётной записью, чтобы копии создавались без запроса. Используйте тот же пароль, что и для других копий."_q);
	map.insert(
		u"Scheduling"_q,
		u"Расписание"_q);
	map.insert(
		u"Search chats"_q,
		u"Поиск чатов"_q);
	map.insert(
		u"Search chats and actions\u2026"_q,
		u"Поиск чатов и действий\u2026"_q);
	map.insert(
		u"Search kept messages"_q,
		u"Поиск сохранённых сообщений"_q);
	map.insert(
		u"Search the vault"_q,
		u"Поиск в хранилище"_q);
	map.insert(
		u"Security"_q,
		u"Безопасность"_q);
	map.insert(
		u"See who talks the most and when, in any chat."_q,
		u"Узнайте, кто и когда пишет больше всех, в любом чате."_q);
	map.insert(
		u"Select"_q,
		u"Выбрать"_q);
	map.insert(
		u"Select chats"_q,
		u"Выбрать чаты"_q);
	map.insert(
		u"Select chats..."_q,
		u"Выбрать чаты..."_q);
	map.insert(
		u"Send as button"_q,
		u"Кнопка «Отправить от имени»"_q);
	map.insert(
		u"Send this GIF?"_q,
		u"Отправить этот GIF?"_q);
	map.insert(
		u"Send this sticker?"_q,
		u"Отправить этот стикер?"_q);
	map.insert(
		u"Send this voice message?"_q,
		u"Отправить это голосовое сообщение?"_q);
	map.insert(
		u"Send without link previews"_q,
		u"Отправлять без превью ссылок"_q);
	map.insert(
		u"Sender"_q,
		u"Отправитель"_q);
	map.insert(
		u"Sender DC"_q,
		u"DC отправителя"_q);
	map.insert(
		u"Sender ID"_q,
		u"ID отправителя"_q);
	map.insert(
		u"Sending"_q,
		u"Отправка"_q);
	map.insert(
		u"Sent by you"_q,
		u"Отправлено вами"_q);
	map.insert(
		u"Set"_q,
		u"Задан"_q);
	map.insert(
		u"Set reminder"_q,
		u"Установить напоминание"_q);
	map.insert(
		u"Settings"_q,
		u"Настройки"_q);
	map.insert(
		u"Shapes and type"_q,
		u"Формы и шрифт"_q);
	map.insert(
		u"Share theme"_q,
		u"Поделиться темой"_q);
	map.insert(
		u"Shared by Opal users. Click one to apply it."_q,
		u"Темы от пользователей Opal. Нажмите на тему, чтобы применить её."_q);
	map.insert(
		u"Sharp"_q,
		u"Острые"_q);
	map.insert(
		u"Shortcuts that take you anywhere in a couple of keys."_q,
		u"Сочетания клавиш, которые приведут куда угодно в пару нажатий."_q);
	map.insert(
		u"Shorter chat rows and tighter messages."_q,
		u"Более низкие строки чатов и плотные сообщения."_q);
	map.insert(
		u"Show IDs"_q,
		u"Показывать ID"_q);
	map.insert(
		u"Show IDs adds user, chat and message IDs to profiles and menus. Admin shortcuts puts Permissions, Administrators, Members and Recent actions in the three-dot menu of chats you manage."_q,
		u"«Показывать ID» добавляет ID пользователей, чатов и сообщений в профили и меню. «Ярлыки администратора» добавляют «Разрешения», «Администраторы», «Участники» и «Недавние действия» в меню «три точки» управляемых вами чатов."_q);
	map.insert(
		u"Show forwards count"_q,
		u"Показывать число пересылок"_q);
	map.insert(
		u"Show full numbers"_q,
		u"Показывать полные числа"_q);
	map.insert(
		u"Show inline results"_q,
		u"Показывать быстрые ответы"_q);
	map.insert(
		u"Show me"_q,
		u"Показать"_q);
	map.insert(
		u"Show or hide Opal"_q,
		u"Показать или скрыть Opal"_q);
	map.insert(
		u"Show seconds in time"_q,
		u"Показывать секунды во времени"_q);
	map.insert(
		u"Show spoilers"_q,
		u"Показывать спойлеры"_q);
	map.insert(
		u"Shows the wallpaper blurred behind the chat list, the folder rail, menus and boxes. Less tint lets more of it through."_q,
		u"Показывает размытые обои за списком чатов, панелью папок, меню и окнами. Чем меньше оттенок, тем больше их видно."_q);
	map.insert(
		u"Sign in to Opal Cloud"_q,
		u"Войти в Opal Cloud"_q);
	map.insert(
		u"Sign in with Telegram"_q,
		u"Войти через Telegram"_q);
	map.insert(
		u"Sign in with Telegram to keep an end-to-end encrypted copy of your Opal setup in the cloud, and restore it on any computer."_q,
		u"Войдите через Telegram, чтобы хранить в облаке копию настроек Opal со сквозным шифрованием и восстанавливать её на любом компьютере."_q);
	map.insert(
		u"Sign in with Telegram to start"_q,
		u"Войдите через Telegram, чтобы начать"_q);
	map.insert(
		u"Signed in"_q,
		u"Вход выполнен"_q);
	map.insert(
		u"Silent broadcast button"_q,
		u"Кнопка тихой публикации"_q);
	map.insert(
		u"Skip"_q,
		u"Пропустить"_q);
	map.insert(
		u"Skip this version"_q,
		u"Пропустить эту версию"_q);
	map.insert(
		u"Smart folders"_q,
		u"Умные папки"_q);
	map.insert(
		u"Smart folders gather unread mentions, chats waiting for your reply, bots and unread chats. Ctrl+K searches chats and actions from anywhere."_q,
		u"Умные папки собирают непрочитанные упоминания, чаты, ждущие вашего ответа, ботов и непрочитанные чаты. Ctrl+K ищет чаты и действия откуда угодно."_q);
	map.insert(
		u"Smooth scrolling"_q,
		u"Плавная прокрутка"_q);
	map.insert(
		u"Smooth scrolling makes each mouse wheel step glide instead of jumping; touchpads are not affected. The aurora drifts soft light over the wallpaper while the window is active."_q,
		u"Плавная прокрутка делает каждый шаг колеса мыши плавным, без скачков; на тачпады не влияет. Аврора мягко переливается поверх обоев, пока окно активно."_q);
	map.insert(
		u"Snow effect"_q,
		u"Эффект снега"_q);
	map.insert(
		u"Soft moving light behind your chats."_q,
		u"Мягкий движущийся свет за вашими чатами."_q);
	map.insert(
		u"Split view"_q,
		u"Разделённый вид"_q);
	map.insert(
		u"Star messages for later, set up folders in a tap."_q,
		u"Отмечайте сообщения на потом и настраивайте папки в одно касание."_q);
	map.insert(
		u"Start messaging"_q,
		u"Начать общение"_q);
	map.insert(
		u"Stats saved."_q,
		u"Статистика сохранена."_q);
	map.insert(
		u"Status"_q,
		u"Статус"_q);
	map.insert(
		u"Stealth viewing"_q,
		u"Скрытый просмотр"_q);
	map.insert(
		u"Stealth viewing is off. Stories you open now count as viewed."_q,
		u"Скрытый просмотр выключен. Открытые истории будут отмечаться как просмотренные."_q);
	map.insert(
		u"Stealth viewing is on. Nobody sees that you watched their stories."_q,
		u"Скрытый просмотр включён. Никто не увидит, что вы смотрели их истории."_q);
	map.insert(
		u"Sticker saved."_q,
		u"Стикер сохранён."_q);
	map.insert(
		u"Sticker size"_q,
		u"Размер стикеров"_q);
	map.insert(
		u"Stickers"_q,
		u"Стикеры"_q);
	map.insert(
		u"Stop"_q,
		u"Остановить"_q);
	map.insert(
		u"Stop and show"_q,
		u"Остановить и показать"_q);
	map.insert(
		u"Stop stealth viewing"_q,
		u"Выключить скрытый просмотр"_q);
	map.insert(
		u"Stop this recurring message? Copies that are already scheduled stay in the chat's scheduled messages, where you can delete them."_q,
		u"Остановить это повторяющееся сообщение? Уже запланированные копии останутся в отложенных сообщениях чата, где их можно удалить."_q);
	map.insert(
		u"Stop translating automatically"_q,
		u"Не переводить автоматически"_q);
	map.insert(
		u"Stopped at the %1 newest"_q,
		u"Остановлено на %1 последних"_q);
	map.insert(
		u"Stopped early (%1)"_q,
		u"Остановлено досрочно (%1)"_q);
	map.insert(
		u"Strip tracking from links"_q,
		u"Удалять трекинг из ссылок"_q);
	map.insert(
		u"Suggest post button"_q,
		u"Кнопка предложения поста"_q);
	map.insert(
		u"Sun"_q,
		u"Вс"_q);
	map.insert(
		u"Sunset"_q,
		u"Закат"_q);
	map.insert(
		u"Swap icon styles, round or sharpen the corners."_q,
		u"Меняйте стиль значков, скругляйте или заостряйте углы."_q);
	map.insert(
		u"Tab style"_q,
		u"Стиль вкладок"_q);
	map.insert(
		u"Tabs for your open chats above the messages."_q,
		u"Вкладки открытых чатов над сообщениями."_q);
	map.insert(
		u"Take the tour"_q,
		u"Пройти тур"_q);
	map.insert(
		u"Teal"_q,
		u"Бирюзовый"_q);
	map.insert(
		u"Teal and violet with the heaviest frost."_q,
		u"Бирюза и фиолетовый с самым сильным матовым эффектом."_q);
	map.insert(
		u"Telegram account: %1"_q,
		u"Аккаунт Telegram: %1"_q);
	map.insert(
		u"Telegram asked to slow down, so these are the newest messages only"_q,
		u"Telegram попросил притормозить, поэтому здесь только последние сообщения"_q);
	map.insert(
		u"Telegram, with more privacy, speed and style.\nUnofficial, built on Telegram Desktop."_q,
		u"Telegram — больше приватности, скорости и стиля.\nНеофициальный, на основе Telegram Desktop."_q);
	map.insert(
		u"Text and icons"_q,
		u"Текст и значки"_q);
	map.insert(
		u"Text in deleted or edited messages"_q,
		u"Текст удалённых или изменённых сообщений"_q);
	map.insert(
		u"Text only"_q,
		u"Только текст"_q);
	map.insert(
		u"Text snippets"_q,
		u"Текстовые сниппеты"_q);
	map.insert(
		u"The cloud answered with an error (%1)."_q,
		u"Облако ответило ошибкой (%1)."_q);
	map.insert(
		u"The cloud gave an unexpected link."_q,
		u"Облако вернуло неожиданную ссылку."_q);
	map.insert(
		u"The cloud is full right now. Try again later."_q,
		u"Облако сейчас заполнено. Попробуйте позже."_q);
	map.insert(
		u"The code expired. Close this and try again."_q,
		u"Срок действия кода истёк. Закройте окно и попробуйте снова."_q);
	map.insert(
		u"The default look: violet accent, soft glass, theme bubbles."_q,
		u"Стандартный вид: фиолетовый акцент, мягкое стекло, пузыри темы."_q);
	map.insert(
		u"The default pack is used for icons another pack doesn't replace. To add your own pack, pick a folder of SVG files named like the menu icons, for example menu_copy.svg."_q,
		u"Стандартный набор используется для значков, которые другой набор не заменяет. Чтобы добавить свой набор, выберите папку SVG-файлов с именами как у значков меню, например menu_copy.svg."_q);
	map.insert(
		u"The download failed. Try again later."_q,
		u"Загрузка не удалась. Попробуйте позже."_q);
	map.insert(
		u"The download is damaged. Try again later."_q,
		u"Загруженный файл повреждён. Попробуйте позже."_q);
	map.insert(
		u"The file is encrypted with this password. Without it the backup can't be opened, so keep it safe."_q,
		u"Файл шифруется этим паролем. Без него резервную копию не открыть, так что храните его надёжно."_q);
	map.insert(
		u"The folder can't hold that many chats."_q,
		u"В папку нельзя добавить столько чатов."_q);
	map.insert(
		u"The frosted glass over your chats, and a little motion behind them."_q,
		u"Матовое стекло поверх ваших чатов и немного движения за ними."_q);
	map.insert(
		u"The frosted pills of the chat header, pinned bar and message field."_q,
		u"Матовые плашки шапки чата, закреплённого сообщения и поля ввода."_q);
	map.insert(
		u"The little extras that save time every day."_q,
		u"Мелочи, которые каждый день экономят время."_q);
	map.insert(
		u"The online gallery could not be reached. It lists themes from the Opal repository once that is public; the built-in ones above work offline."_q,
		u"Не удалось открыть онлайн-галерею. Она показывает темы из репозитория Opal, когда он станет публичным; встроенные темы выше работают офлайн."_q);
	map.insert(
		u"The status line is the \"online\", \"typing\" or member count under the name. Chat tabs keep chats you open in a strip over the messages; middle-click closes one."_q,
		u"Строка статуса — это «в сети», «печатает» или число участников под названием. Вкладки чатов держат открытые чаты в полосе над сообщениями; средний клик закрывает вкладку."_q);
	map.insert(
		u"The sticker is still loading."_q,
		u"Стикер ещё загружается."_q);
	map.insert(
		u"The vault is empty. Right-click a message and choose Save to vault. A copy is kept here, encrypted, even if the message is deleted."_q,
		u"Хранилище пусто. Нажмите правой кнопкой на сообщение и выберите «Сохранить в хранилище». Зашифрованная копия останется здесь, даже если сообщение удалят."_q);
	map.insert(
		u"The whole window shows this theme now."_q,
		u"Теперь всё окно показывает эту тему."_q);
	map.insert(
		u"Theme loaded."_q,
		u"Тема загружена."_q);
	map.insert(
		u"Theme preview"_q,
		u"Предпросмотр тем"_q);
	map.insert(
		u"Theme saved. Send the file to anyone using Opal."_q,
		u"Тема сохранена. Отправьте файл любому, кто пользуется Opal."_q);
	map.insert(
		u"Theme store"_q,
		u"Магазин тем"_q);
	map.insert(
		u"Themes"_q,
		u"Темы"_q);
	map.insert(
		u"This backup could not be read."_q,
		u"Не удалось прочитать эту резервную копию."_q);
	map.insert(
		u"This backup is locked. Enter the password it was saved with."_q,
		u"Эта резервная копия защищена. Введите пароль, с которым она была сохранена."_q);
	map.insert(
		u"This backup is too big for the cloud (5 MB at most)."_q,
		u"Резервная копия слишком велика для облака (не более 5 МБ)."_q);
	map.insert(
		u"This backup is too big for the cloud. Try without the vault."_q,
		u"Резервная копия слишком велика для облака. Попробуйте без хранилища."_q);
	map.insert(
		u"This file is not an Opal backup."_q,
		u"Это не резервная копия Opal."_q);
	map.insert(
		u"This file is not an Opal theme."_q,
		u"Это не тема Opal."_q);
	map.insert(
		u"This theme could not be read."_q,
		u"Не удалось прочитать эту тему."_q);
	map.insert(
		u"Thu"_q,
		u"Чт"_q);
	map.insert(
		u"Tint"_q,
		u"Оттенок"_q);
	map.insert(
		u"Today"_q,
		u"Сегодня"_q);
	map.insert(
		u"Too big for the cloud. Turn off the vault."_q,
		u"Слишком велико для облака. Отключите хранилище."_q);
	map.insert(
		u"Too many tries. Wait a minute and try again."_q,
		u"Слишком много попыток. Подождите минуту и попробуйте снова."_q);
	map.insert(
		u"Tools"_q,
		u"Инструменты"_q);
	map.insert(
		u"Tracking parameters are cut from links you send."_q,
		u"Из отправляемых ссылок удаляются параметры отслеживания."_q);
	map.insert(
		u"Translate"_q,
		u"Перевести"_q);
	map.insert(
		u"Translate before sending..."_q,
		u"Перевести перед отправкой..."_q);
	map.insert(
		u"Translate chats without Premium"_q,
		u"Перевод чатов без Premium"_q);
	map.insert(
		u"Translation"_q,
		u"Перевод"_q);
	map.insert(
		u"Trim the chat list and the chat header down to what you use."_q,
		u"Оставьте в списке чатов и шапке чата только то, чем пользуетесь."_q);
	map.insert(
		u"Try a chat name, @username or an action"_q,
		u"Введите название чата, @имя пользователя или действие"_q);
	map.insert(
		u"Try a few, the app changes as you click."_q,
		u"Попробуйте несколько — приложение меняется по клику."_q);
	map.insert(
		u"Try a store theme before keeping it."_q,
		u"Попробуйте тему из магазина, прежде чем оставить её."_q);
	map.insert(
		u"Trying it right now, looks great"_q,
		u"Как раз пробую, выглядит отлично"_q);
	map.insert(
		u"Tue"_q,
		u"Вт"_q);
	map.insert(
		u"Turn a chat type off to stop showing reactions under its messages."_q,
		u"Выключите тип чата, чтобы не показывать реакции под его сообщениями."_q);
	map.insert(
		u"Turn off what you never use. Save and Repeat are Opal's own: one click to Saved Messages, or the same message sent again."_q,
		u"Выключите то, чем никогда не пользуетесь. «Сохранить» и «Повторить» — функции Opal: один клик в Избранное или повторная отправка того же сообщения."_q);
	map.insert(
		u"Choose what to turn on before you start chatting."_q,
		u"Выберите, что включить перед началом общения."_q);
	map.insert(
		u"Turn these on now or later in Opal Preferences."_q,
		u"Включите сейчас или позже в настройках Opal."_q);
	map.insert(
		u"Turned off."_q,
		u"Выключено."_q);
	map.insert(
		u"Turned off: the backup password couldn't be read."_q,
		u"Выключено: не удалось прочитать пароль резервной копии."_q);
	map.insert(
		u"Type 12*(3+4), 5 km, 70 f to c or 100 usd to eur and the answer shows above the field; click it to use it. Rates come from open.er-api.com every 6 hours."_q,
		u"Наберите 12*(3+4), 5 km, 70 f to c или 100 usd to eur — ответ появится над полем ввода; нажмите на него, чтобы вставить. Курсы берутся с open.er-api.com каждые 6 часов."_q);
	map.insert(
		u"Type a sum, a unit or a currency, get the result."_q,
		u"Введите выражение, единицу или валюту — получите результат."_q);
	map.insert(
		u"Typical reply time (median)"_q,
		u"Типичное время ответа (медиана)"_q);
	map.insert(
		u"Unarchive"_q,
		u"Из архива"_q);
	map.insert(
		u"Unhide"_q,
		u"Показать"_q);
	map.insert(
		u"Unhide chat"_q,
		u"Показать чат"_q);
	map.insert(
		u"Unit converter"_q,
		u"Конвертер единиц"_q);
	map.insert(
		u"Unknown"_q,
		u"Неизвестно"_q);
	map.insert(
		u"Unlimited recent stickers"_q,
		u"Неограниченные недавние стикеры"_q);
	map.insert(
		u"Unlimited recent stickers shows every recent sticker the server keeps, not just 20."_q,
		u"Показываются все недавние стикеры, которые хранит сервер, а не только 20."_q);
	map.insert(
		u"Unlink"_q,
		u"Отвязать"_q);
	map.insert(
		u"Unlink cloud backup on this PC? Your backups stay in the cloud; manage or delete them on opal.orreinis.me/account."_q,
		u"Отвязать облачные копии на этом ПК? Копии останутся в облаке; управлять ими или удалить их можно на opal.orreinis.me/account."_q);
	map.insert(
		u"Unlink this PC"_q,
		u"Отвязать этот ПК"_q);
	map.insert(
		u"Unlock"_q,
		u"Разблокировать"_q);
	map.insert(
		u"Unlock chat"_q,
		u"Разблокировать чат"_q);
	map.insert(
		u"Unlock the chat in Opal"_q,
		u"Разблокировать чат в Opal"_q);
	map.insert(
		u"Unlock with Windows Hello"_q,
		u"Разблокировка через Windows Hello"_q);
	map.insert(
		u"Unmute"_q,
		u"Включить звук"_q);
	map.insert(
		u"Unmuted"_q,
		u"Звук включён"_q);
	map.insert(
		u"Unread"_q,
		u"Непрочитанные"_q);
	map.insert(
		u"Unread mentions"_q,
		u"Непрочитанные упоминания"_q);
	map.insert(
		u"Update Opal"_q,
		u"Обновить Opal"_q);
	map.insert(
		u"Update available"_q,
		u"Доступно обновление"_q);
	map.insert(
		u"Update now"_q,
		u"Обновить сейчас"_q);
	map.insert(
		u"Updates"_q,
		u"Обновления"_q);
	map.insert(
		u"Updates and backup"_q,
		u"Обновления и резервные копии"_q);
	map.insert(
		u"Updates, downloads and FAQ: "_q,
		u"Обновления, загрузки и FAQ: "_q);
	map.insert(
		u"Updates, export, reset"_q,
		u"Обновления, экспорт, сброс"_q);
	map.insert(
		u"Uploading the backup..."_q,
		u"Загрузка резервной копии..."_q);
	map.insert(
		u"Use the same password each time, so any of your backups opens with it."_q,
		u"Используйте каждый раз один и тот же пароль, чтобы им открывалась любая из копий."_q);
	map.insert(
		u"Use theme color"_q,
		u"Цвет темы"_q);
	map.insert(
		u"Used in the taskbar, the tray and notifications."_q,
		u"Используется на панели задач, в трее и в уведомлениях."_q);
	map.insert(
		u"Vault"_q,
		u"Хранилище"_q);
	map.insert(
		u"Version %1"_q,
		u"Версия %1"_q);
	map.insert(
		u"Video messages"_q,
		u"Видеосообщения"_q);
	map.insert(
		u"Video speed"_q,
		u"Скорость видео"_q);
	map.insert(
		u"Videos"_q,
		u"Видео"_q);
	map.insert(
		u"Views"_q,
		u"Просмотры"_q);
	map.insert(
		u"Violet"_q,
		u"Фиолетовая"_q);
	map.insert(
		u"Voice message speed"_q,
		u"Скорость голосовых сообщений"_q);
	map.insert(
		u"Voice messages"_q,
		u"Голосовые сообщения"_q);
	map.insert(
		u"Waiting for your reply"_q,
		u"Ждут вашего ответа"_q);
	map.insert(
		u"Warm amber and coral, square-ish bubbles."_q,
		u"Тёплый янтарь и коралл, почти квадратные пузыри."_q);
	map.insert(
		u"Watch stories unseen"_q,
		u"Смотреть истории незаметно"_q);
	map.insert(
		u"Wed"_q,
		u"Ср"_q);
	map.insert(
		u"A Telegram client with more privacy.\nMake it yours."_q,
		u"Клиент Telegram с большей приватностью.\nНастройте его по-своему."_q);
	map.insert(
		u"Unofficial · Built on Telegram Desktop"_q,
		u"Неофициальный клиент · На базе Telegram Desktop"_q);
	map.insert(
		u"Welcome to Opal"_q,
		u"Добро пожаловать в Opal"_q);
	map.insert(
		u"Welcome tour"_q,
		u"Знакомство с Opal"_q);
	map.insert(
		u"What's new in Opal"_q,
		u"Что нового в Opal"_q);
	map.insert(
		u"What's new in Opal 1.2"_q,
		u"Что нового в Opal 1.2"_q);
	map.insert(
		u"When messages are sent"_q,
		u"Когда отправляются сообщения"_q);
	map.insert(
		u"When people write, top words, reply times."_q,
		u"Когда пишут, частые слова, время ответа."_q);
	map.insert(
		u"Who writes most"_q,
		u"Кто пишет больше всех"_q);
	map.insert(
		u"Wide channel posts"_q,
		u"Широкие посты в каналах"_q);
	map.insert(
		u"Worked out on this computer from your chat list. Waiting for your reply lists private chats whose last message, from the last 24 hours, is theirs."_q,
		u"Вычисляется на этом компьютере по списку чатов. «Ждут вашего ответа» — личные чаты, где последнее сообщение за последние 24 часа написано собеседником."_q);
	map.insert(
		u"Wrong password, or the file is damaged."_q,
		u"Неверный пароль или файл повреждён."_q);
	map.insert(
		u"Wrong password."_q,
		u"Неверный пароль."_q);
	map.insert(
		u"You have reached the folder limit."_q,
		u"Достигнут лимит папок."_q);
	map.insert(
		u"You have the latest version, Opal %1."_q,
		u"У вас последняя версия, Opal %1."_q);
	map.insert(
		u"Your Opal preferences, colors, snippets, bookmarks and folders are encrypted on this PC with your backup password, then uploaded. The server can't read them, and can't recover a forgotten password."_q,
		u"Ваши настройки Opal, цвета, сниппеты, закладки и папки шифруются на этом ПК паролем резервной копии, а затем загружаются. Сервер не может их прочитать и не сможет восстановить забытый пароль."_q);
	map.insert(
		u"Your cloud session ended. Link your account again."_q,
		u"Облачная сессия завершилась. Привяжите аккаунт снова."_q);
	map.insert(
		u"Your cloud storage"_q,
		u"Ваше облачное хранилище"_q);
	map.insert(
		u"Your look, your hours"_q,
		u"Ваш вид, ваше время"_q);
	map.insert(
		u"Your previous look is back."_q,
		u"Прежний вид возвращён."_q);
	map.insert(
		u"Your style"_q,
		u"Ваш стиль"_q);
	map.insert(
		u"Zip archive (*.zip)"_q,
		u"Архив ZIP (*.zip)"_q);
	map.insert(
		u"\" added."_q,
		u"» добавлена."_q);
	map.insert(
		u"amoled black oled"_q,
		u"amoled black oled чёрный"_q);
	map.insert(
		u"archive folder"_q,
		u"archive folder архив папка"_q);
	map.insert(
		u"aurora wallpaper background animation"_q,
		u"aurora wallpaper background animation аврора обои фон анимация"_q);
	map.insert(
		u"bookmark star favorite"_q,
		u"bookmark star favorite закладка избранное"_q);
	map.insert(
		u"bookmark starred favorite"_q,
		u"bookmark starred favorite закладка избранное"_q);
	map.insert(
		u"bulk many several multiple mute archive read folder select chats"_q,
		u"bulk many several multiple mute archive read folder select chats массово несколько звук архив прочитать папка выбрать чаты"_q);
	map.insert(
		u"copy markdown text clipboard"_q,
		u"copy markdown text clipboard копировать текст буфер"_q);
	map.insert(
		u"dark theme light toggle"_q,
		u"dark theme light toggle тёмная тема светлая переключить ночной"_q);
	map.insert(
		u"deleted edited history search find removed old"_q,
		u"deleted edited history search find removed old удалённые изменённые история поиск найти старые"_q);
	map.insert(
		u"export save backup html json archive download"_q,
		u"export save backup html json archive download экспорт сохранить копия архив скачать"_q);
	map.insert(
		u"folders filters unread bots groups channels"_q,
		u"folders filters unread bots groups channels папки фильтры непрочитанные боты группы каналы"_q);
	map.insert(
		u"forward send share"_q,
		u"forward send share переслать отправить поделиться"_q);
	map.insert(
		u"ghost online offline privacy"_q,
		u"ghost online offline privacy призрак в сети не в сети приватность"_q);
	map.insert(
		u"ghost read receipts privacy"_q,
		u"ghost read receipts privacy призрак прочтение приватность"_q);
	map.insert(
		u"ghost typing privacy"_q,
		u"ghost typing privacy призрак набор текста приватность"_q);
	map.insert(
		u"glass blur frosted"_q,
		u"glass blur frosted стекло размытие матовое"_q);
	map.insert(
		u"hidden locked private secret"_q,
		u"hidden locked private secret скрытые заблокированные личные секретные"_q);
	map.insert(
		u"hide blur streamer boss screen share cover"_q,
		u"hide blur streamer boss screen share cover скрыть размыть стример экран демонстрация"_q);
	map.insert(
		u"keywords notify mentions muted alert"_q,
		u"keywords notify mentions muted alert ключевые слова уведомления упоминания оповещение"_q);
	map.insert(
		u"link url copy share"_q,
		u"link url copy share ссылка копировать поделиться"_q);
	map.insert(
		u"links preview web page"_q,
		u"links preview web page ссылки превью страница"_q);
	map.insert(
		u"links utm tracking privacy"_q,
		u"links utm tracking privacy ссылки трекинг приватность"_q);
	map.insert(
		u"mentions unanswered reply bots unread filter folder"_q,
		u"mentions unanswered reply bots unread filter folder упоминания без ответа ответ боты непрочитанные фильтр папка"_q);
	map.insert(
		u"news announcements changelog posts updates opal"_q,
		u"news announcements changelog posts updates opal новости объявления изменения обновления"_q);
	map.insert(
		u"opal settings ghost glass"_q,
		u"opal settings ghost glass настройки призрак стекло"_q);
	map.insert(
		u"panic boss hide lock tray passcode"_q,
		u"panic boss hide lock tray passcode паника скрыть заблокировать трей код"_q);
	map.insert(
		u"people friends"_q,
		u"people friends люди друзья контакты"_q);
	map.insert(
		u"phone recent"_q,
		u"phone recent телефон недавние звонки"_q);
	map.insert(
		u"preferences options"_q,
		u"preferences options настройки параметры"_q);
	map.insert(
		u"privacy streamer blur hide screen"_q,
		u"privacy streamer blur hide screen приватность стример размытие скрыть экран"_q);
	map.insert(
		u"repeat schedule scheduled every weekly daily"_q,
		u"repeat schedule scheduled every weekly daily повтор расписание отложенные еженедельно ежедневно"_q);
	map.insert(
		u"saved favorites notes cloud"_q,
		u"saved favorites notes cloud избранное заметки облако сохранённые"_q);
	map.insert(
		u"smooth scroll wheel mouse animation"_q,
		u"smooth scroll wheel mouse animation плавная прокрутка колесо мышь анимация"_q);
	map.insert(
		u"snippets expand"_q,
		u"snippets expand сниппеты шаблоны развернуть"_q);
	map.insert(
		u"snow winter"_q,
		u"snow winter снег зима"_q);
	map.insert(
		u"split side by side two chats window tile"_q,
		u"split side by side two chats window tile разделить рядом два чата окно"_q);
	map.insert(
		u"statistics count messages"_q,
		u"statistics count messages статистика количество сообщения"_q);
	map.insert(
		u"statistics heatmap words senders reply time analyze"_q,
		u"statistics heatmap words senders reply time analyze статистика карта слова отправители время ответа анализ"_q);
	map.insert(
		u"tabs navigation"_q,
		u"tabs navigation вкладки навигация"_q);
	map.insert(
		u"themes gallery colors look style opaltheme download"_q,
		u"themes gallery colors look style opaltheme download темы галерея цвета вид стиль скачать"_q);
	map.insert(
		u"translate language"_q,
		u"translate language перевести язык"_q);
	map.insert(
		u"update upgrade new version release download opal"_q,
		u"update upgrade new version release download opal обновление новая версия выпуск скачать"_q);
	map.insert(
		u"vault keep encrypted save"_q,
		u"vault keep encrypted save хранилище сохранить зашифровать"_q);
	map.insert(
		u"vault saved encrypted kept messages"_q,
		u"vault saved encrypted kept messages хранилище сохранённые зашифрованные сообщения"_q);
	map.insert(
		u"welcome tour intro features what's new help opal"_q,
		u"welcome tour intro features what's new help opal знакомство тур возможности что нового помощь"_q);
	map.insert(
		u"what's new whats new changes release notes update changelog"_q,
		u"what's new whats new changes release notes update changelog что нового изменения обновление"_q);
	map.insert(
		u"Folder tags without Premium"_q,
		u"Теги папок без Premium"_q);
	map.insert(
		u"Shows folder tags under chat names and lets you pick a tag color in each folder's settings. The colors are kept on this PC only, so other devices don't see them."_q,
		u"Показывает теги папок под названиями чатов и позволяет выбрать цвет тега в настройках каждой папки. Цвета хранятся только на этом ПК, другие устройства их не видят."_q);
	map.insert(
		u"Chat color"_q,
		u"Цвет чата"_q);
	map.insert(
		u"The color of your bubbles in this chat. Only you see it."_q,
		u"Цвет ваших сообщений в этом чате. Его видите только вы."_q);
	map.insert(
		u"Custom"_q,
		u"Свой"_q);
	map.insert(
		u"A message in a locked or hidden chat."_q,
		u"Сообщение в заблокированном или скрытом чате."_q);
	map.insert(
		u"Reminder"_q,
		u"Напоминание"_q);
	map.insert(
		u"Reminders"_q,
		u"Напоминания"_q);
	map.insert(
		u"Open message"_q,
		u"Открыть сообщение"_q);
	map.insert(
		u"In 10 minutes"_q,
		u"Через 10 минут"_q);
	map.insert(
		u"In 20 minutes"_q,
		u"Через 20 минут"_q);
	map.insert(
		u"In 1 hour"_q,
		u"Через час"_q);
	map.insert(
		u"In 3 hours"_q,
		u"Через 3 часа"_q);
	map.insert(
		u"Tomorrow at 9:00"_q,
		u"Завтра в 9:00"_q);
	map.insert(
		u"Pick a time\u2026"_q,
		u"Выбрать время\u2026"_q);
	map.insert(
		u"Through Saved Messages\u2026"_q,
		u"Через Избранное\u2026"_q);
	map.insert(
		u"Reminder set for %1."_q,
		u"Напоминание установлено на %1."_q);
	map.insert(
		u"No reminders yet. Right-click a message and choose Remind me."_q,
		u"Напоминаний пока нет. Нажмите на сообщение правой кнопкой и выберите «Напомнить»."_q);
	map.insert(
		u"Reminders come while Opal is running, the missed ones when it starts. Click one to remove it."_q,
		u"Напоминания приходят, пока Opal запущен, а пропущенные — при запуске. Нажмите на напоминание, чтобы удалить его."_q);
	map.insert(
		u"remind reminder alarm later message"_q,
		u"remind reminder alarm later message напоминание напомнить сообщение"_q);
	map.insert(
		u"Preview chats when hovering their tabs"_q,
		u"Показывать чат при наведении на вкладку"_q);
	map.insert(
		u"Reopen closed tab"_q,
		u"Вернуть закрытую вкладку"_q);
	map.insert(
		u"tabs restore undo closed"_q,
		u"tabs restore undo closed вкладка вернуть закрытая"_q);
	map.insert(
		u"New tab group"_q,
		u"Новая группа вкладок"_q);
	map.insert(
		u"New tab group\u2026"_q,
		u"Новая группа вкладок\u2026"_q);
	map.insert(
		u"Edit tab group"_q,
		u"Изменить группу вкладок"_q);
	map.insert(
		u"Edit group\u2026"_q,
		u"Изменить группу\u2026"_q);
	map.insert(
		u"Group name"_q,
		u"Название группы"_q);
	map.insert(
		u"Move to group"_q,
		u"В группу"_q);
	map.insert(
		u"Remove from group"_q,
		u"Убрать из группы"_q);
	map.insert(
		u"Cleanup"_q,
		u"Очистка"_q);
	map.insert(
		u"Find duplicate media"_q,
		u"Найти дубликаты медиа"_q);
	map.insert(
		u"Choose a folder. Opal compares media by content and removes duplicate copies, keeping the first file it finds."_q,
		u"Выберите папку. Opal сравнит медиафайлы по содержимому и удалит дубликаты, сохранив первый найденный файл."_q);
	map.insert(
		u"Select a folder to scan for duplicate media"_q,
		u"Выберите папку для поиска дубликатов медиа"_q);
	map.insert(
		u"Scanning for duplicate media…"_q,
		u"Поиск дубликатов медиа…"_q);
	map.insert(
		u"Found %1 duplicate media files (%2). Delete them?"_q,
		u"Найдено дубликатов медиафайлов: %1 (%2). Удалить их?"_q);
	map.insert(
		u"Removed %1 duplicate media files and freed %2."_q,
		u"Удалено дубликатов медиафайлов: %1. Освобождено: %2."_q);
	map.insert(
		u"No duplicate media found."_q,
		u"Дубликаты медиа не найдены."_q);
	map.insert(
		u"Ungroup tabs"_q,
		u"Разгруппировать"_q);
	map.insert(
		u"Close group"_q,
		u"Закрыть группу"_q);
}

} // namespace Opal::details
