#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QIcon>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollBar>
#include <QShortcut>
#include <QStack>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextStream>
#include <QTimer>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iostream>
#include <string>
#include <thread>

namespace {

struct ThemeConfig {
    QString name = QStringLiteral("default");

    // Window
    int windowWidth = 484;
    int windowHeight = 467;
    QColor background = QColor("#212421");
    QColor selectionBackground = QColor("#3A423A");
    QColor selectionText = QColor("#FFFFFF");
    QColor dividerColor = QColor(255, 255, 255, 55);
    QColor scrollbarColor = QColor("#3A3F3A");

    // Header
    QString headerFontFamily = QStringLiteral("Inter");
    int headerFontSize = 14;
    QFont::Weight headerFontWeight = QFont::DemiBold;
    QColor activeTabColor = QColor("#FFFFFF");
    QColor inactiveTabColor = QColor(255, 255, 255, 128);
    QColor hoverTabColor = QColor(255, 255, 255, 204);
    QColor plusColor = QColor("#FFFFFF");
    QColor plusHoverColor = QColor("#AAFFE4");

    // Editor
    QString editorFontFamily = QStringLiteral("Inter");
    int editorFontSize = 16;
    QFont::Weight editorFontWeight = QFont::Normal;

    // Footer active tool icon color (bold, italic, bigger, smaller)
    QColor activeToolColor = QColor("#AAFFE4");

    // 4 bottom-right text/highlighter swatches (from Figma variables)
    std::array<QColor, 4> textColors = {
        QColor("#FFFFFF"), // swatch_1
        QColor("#FF8FBE"), // swatch_2
        QColor("#F4D76E"), // swatch_3
        QColor("#AAFFE4")  // bright_blue
    };
};

struct KeybindingsConfig {
    QString newTab = QStringLiteral("jj+t");
    QString newTabAlt = QStringLiteral("Ctrl+T");
    QString closeTab = QStringLiteral("Ctrl+W");
    QString reopenClosedTab = QStringLiteral("Ctrl+Shift+T");
    QString save = QStringLiteral("Ctrl+S");
    QString renameTab = QStringLiteral("jj+r");
    QString renameTabAlt = QStringLiteral("F2");
    QString nextTab = QStringLiteral("jj+]");
    QString nextTabAlt = QStringLiteral("Ctrl+Tab");
    QString prevTab = QStringLiteral("jj+[");
    QString prevTabAlt = QStringLiteral("Ctrl+Shift+Tab");
    QString zoomIn = QStringLiteral("Ctrl+=");
    QString zoomOut = QStringLiteral("Ctrl+-");
    QString zoomReset = QStringLiteral("Ctrl+0");

    QString dividerTrigger = QStringLiteral("---");

    QString leaderTrigger = QStringLiteral("jj");
    qint64 leaderTimeoutMs = 350;
    std::array<QString, 4> colorKeys = {
        QStringLiteral("j"),
        QStringLiteral("k"),
        QStringLiteral("l"),
        QStringLiteral(";")
    };
    std::array<QString, 4> formatKeys = {
        QStringLiteral("a"), // Bold
        QStringLiteral("s"), // Italic
        QStringLiteral("d"), // Bullet list
        QStringLiteral("f")  // Checkbox list
    };

    QString newTabTrigger;
    qint64 newTabTimeoutMs = 350;
    QString deleteLineTrigger = QStringLiteral("dd");
    qint64 deleteLineTimeoutMs = 350;
    QString searchTrigger = QStringLiteral("\\\\");
    qint64 searchTimeoutMs = 350;
    QString findReplaceTrigger = QStringLiteral("//");
    qint64 findReplaceTimeoutMs = 350;
    QString findReplaceAlt = QStringLiteral("Ctrl+F");
    QString resetFormatKey = QStringLiteral("h");
    QString highlightModeKey = QStringLiteral("u");
    QString lineNumbersKey = QStringLiteral("n");
    int fontSizeStep = 4;
};

struct AppConfig {
    QString themeName = QStringLiteral("default");
    QString notesDir;
    KeybindingsConfig keys;
    ThemeConfig theme;
    QString configFilePath;
    QString themeFilePath;
    QString themesDirPath;
};

struct ClosedNote {
    QString title;
    QString trashFilePath;
    QJsonArray styleSpans;
    QString activeColor;
    int activeColorIndex = 0;
    bool activeBold = false;
    bool activeItalic = false;
    int activeFontSize = 16;
    bool highlightMode = false;
    bool showLineNumbers = false;
    int index = -1;
};

QFont::Weight parseFontWeight(const QString &w, QFont::Weight fallback) {
    QString lower = w.trimmed().toLower();
    if (lower == QLatin1String("thin")) return QFont::Thin;
    if (lower == QLatin1String("extralight")) return QFont::ExtraLight;
    if (lower == QLatin1String("light")) return QFont::Light;
    if (lower == QLatin1String("normal") || lower == QLatin1String("regular")) return QFont::Normal;
    if (lower == QLatin1String("medium")) return QFont::Medium;
    if (lower == QLatin1String("semibold") || lower == QLatin1String("demibold")) return QFont::DemiBold;
    if (lower == QLatin1String("bold")) return QFont::Bold;
    if (lower == QLatin1String("extrabold")) return QFont::ExtraBold;
    if (lower == QLatin1String("black")) return QFont::Black;
    return fallback;
}

QColor parseColor(const QString &str, const QColor &fallback) {
    QString s = str.trimmed();
    if (s.isEmpty()) {
        return fallback;
    }
    QColor c(s);
    return c.isValid() ? c : fallback;
}

double srgbChannelLuminance(double c) {
    return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

double relativeLuminance(const QColor &c) {
    return 0.2126 * srgbChannelLuminance(c.redF())
         + 0.7152 * srgbChannelLuminance(c.greenF())
         + 0.0722 * srgbChannelLuminance(c.blueF());
}

// Picks #000000 or #FFFFFF based on whichever has the higher WCAG 2.1 contrast ratio against bg
QColor contrastTextColor(const QColor &bg) {
    double L = relativeLuminance(bg);
    double contrastWhite = (1.0 + 0.05) / (L + 0.05);
    double contrastBlack = (L + 0.05) / (0.0 + 0.05);
    return (contrastBlack >= contrastWhite) ? QColor("#000000") : QColor("#FFFFFF");
}

QString userConfigDirectory() {
#if defined(Q_OS_MACOS) || defined(Q_OS_ANDROID)
    // macOS: ~/Library/Application Support/mimenotes  |  Android: app-private data dir
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#else
    // Linux: ~/.config/mimenotes  |  Windows: %LOCALAPPDATA%\mimenotes
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
#endif
    if (dir.isEmpty()) {
        dir = QDir::home().filePath(QStringLiteral(".config/mimenotes"));
    }
    return dir;
}

void copyResourceIfMissing(const QString &resourcePath, const QString &destPath) {
    if (QFileInfo::exists(destPath) || !QFile::exists(resourcePath)) {
        return;
    }
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    if (QFile::copy(resourcePath, destPath)) {
        QFile::setPermissions(destPath,
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                              QFileDevice::ReadGroup | QFileDevice::ReadOther);
    }
}

void bootstrapUserConfigIfMissing() {
    QString cfgDir = userConfigDirectory();
    if (cfgDir.isEmpty()) {
        return;
    }
    QDir dir(cfgDir);
    dir.mkpath(QStringLiteral("themes"));
    copyResourceIfMissing(QStringLiteral(":/config.json"), dir.filePath(QStringLiteral("config.json")));

    QDir resThemes(QStringLiteral(":/themes"));
    const QStringList themeFiles = resThemes.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files);
    for (const QString &tf : themeFiles) {
        copyResourceIfMissing(QStringLiteral(":/themes/") + tf, dir.filePath(QStringLiteral("themes/") + tf));
    }
}

QString resolveAssetSvgPath(const QString &fileName) {
    QStringList candidates;
    candidates << QDir::current().filePath("assets/" + fileName);
    candidates << QDir(QCoreApplication::applicationDirPath()).filePath("assets/" + fileName);
    candidates << QDir(userConfigDirectory()).filePath("assets/" + fileName);
    candidates << QDir::home().filePath(".config/mimenotes/assets/" + fileName);
    candidates << (QStringLiteral(":/assets/") + fileName);
    for (const QString &cand : candidates) {
        if (QFileInfo::exists(cand)) {
            return cand;
        }
    }
    return {};
}

void renderTintedSvg(QPainter &painter,
                     const QString &svgPath,
                     const QRect &targetRect,
                     const QColor &tint,
                     qreal dpr) {
    if (svgPath.isEmpty() || targetRect.isEmpty()) {
        return;
    }
    QSvgRenderer renderer(svgPath);
    if (!renderer.isValid()) {
        return;
    }
    QSize pxSize(std::max(1, qRound(targetRect.width() * dpr)),
                 std::max(1, qRound(targetRect.height() * dpr)));
    QPixmap pm(pxSize);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter pmPainter(&pm);
    pmPainter.setRenderHint(QPainter::Antialiasing, true);
    pmPainter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderer.render(&pmPainter, QRectF(0, 0, targetRect.width(), targetRect.height()));
    pmPainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    pmPainter.fillRect(QRectF(0, 0, targetRect.width(), targetRect.height()), tint);
    pmPainter.end();

    painter.drawPixmap(targetRect.topLeft(), pm);
}

QFont makeFontWithFallback(const QString &primaryFamily, int pixelSize, QFont::Weight weight, bool italic = false) {
    QFont font;
    QStringList families;
    if (!primaryFamily.trimmed().isEmpty()) {
        families.append(primaryFamily.trimmed());
    }
    families << QStringLiteral("Inter")
             << QStringLiteral("SF Pro Text")
             << QStringLiteral("Segoe UI")
             << QStringLiteral("Roboto")
             << QStringLiteral("Adwaita Sans")
             << QStringLiteral("Noto Sans")
             << QStringLiteral("Sans Serif");
    families.removeDuplicates();
    font.setFamilies(families);
    font.setPixelSize(std::clamp(pixelSize, 8, 72));
    font.setWeight(weight);
    font.setItalic(italic);
    return font;
}

QFont makeMonospaceFontWithFallback(int pixelSize, QFont::Weight weight = QFont::Normal, bool italic = false) {
    QFont font;
    QStringList families;
    families << QStringLiteral("JetBrainsMono Nerd Font")
             << QStringLiteral("JetBrains Mono")
             << QStringLiteral("Fira Code")
             << QStringLiteral("Cascadia Code")
             << QStringLiteral("SF Mono")
             << QStringLiteral("Menlo")
             << QStringLiteral("Consolas")
             << QStringLiteral("Roboto Mono")
             << QStringLiteral("DejaVu Sans Mono")
             << QStringLiteral("Monospace");
    font.setFamilies(families);
    font.setPixelSize(std::clamp(pixelSize, 8, 72));
    font.setWeight(weight);
    font.setItalic(italic);
    return font;
}

QString expandTilde(const QString &path) {
    QString t = path.trimmed();
    if (t == QLatin1String("~")) {
        return QDir::homePath();
    }
    if (t.startsWith(QLatin1String("~/"))) {
        return QDir::home().filePath(t.mid(2));
    }
    return t;
}

QString defaultNotesDirectory() {
#ifdef Q_OS_ANDROID
    QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty()) {
        return QDir(appData).filePath(QStringLiteral("Mimenotes"));
    }
#endif
    QString docsPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!docsPath.isEmpty() && QDir(docsPath).exists()) {
        return QDir(docsPath).filePath(QStringLiteral("Mimenotes"));
    }
    QString homeDocs = QDir::home().filePath(QStringLiteral("Documents"));
    if (QDir(homeDocs).exists()) {
        return QDir(homeDocs).filePath(QStringLiteral("Mimenotes"));
    }
    return QDir::home().filePath(QStringLiteral("Mimenotes"));
}

QString resolveNotesDirectory(const QString &rawConfigPath) {
    QString raw = rawConfigPath.trimmed();
    if (raw.isEmpty() ||
        raw == QLatin1String("~/Documents/Mimenotes") ||
        raw == QLatin1String("~/Mimenotes") ||
        raw == QLatin1String("~/Notes")) {
        return defaultNotesDirectory();
    }
    return expandTilde(raw);
}

bool isMarkdownFile(const QString &path) {
    return path.endsWith(QLatin1String(".md"), Qt::CaseInsensitive) ||
           path.endsWith(QLatin1String(".markdown"), Qt::CaseInsensitive);
}

QString stripMarkdownForPreview(const QString &line) {
    QString s = line.trimmed();
    static const QRegularExpression kHeadingRe(QStringLiteral("^#{1,6}\\s+"));
    static const QRegularExpression kQuoteRe(QStringLiteral("^>\\s*"));
    static const QRegularExpression kTaskRe(QStringLiteral("^[-*]\\s+\\[[ xX]\\]\\s+"));
    static const QRegularExpression kLinkRe(QStringLiteral("\\[([^\\]]+)\\]\\([^)]+\\)"));
    static const QRegularExpression kTagRe(QStringLiteral("</?(?:span|mark|small|b|strong|i|em)(?:\\s+[^>]*)?>"),
                                           QRegularExpression::CaseInsensitiveOption);
    s.remove(kHeadingRe);
    s.remove(kQuoteRe);
    s.remove(kTaskRe);
    s.replace(kLinkRe, QStringLiteral("\\1"));
    s.remove(kTagRe);
    s.replace(QStringLiteral("***"), QString());
    s.replace(QStringLiteral("**"), QString());
    s.replace(QStringLiteral("~~"), QString());
    s.replace(QStringLiteral("=="), QString());
    s.replace(QLatin1Char('`'), QString());
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return s.trimmed();
}

QString sanitizeTitle(const QString &raw) {
    QString s = raw.trimmed();
    s.replace('/', '-');
    s.replace('\\', '-');
    s.replace('\0', "");
#ifdef Q_OS_WIN
    for (QChar ch : QStringLiteral(":*?\"<>|")) {
        s.replace(ch, '-');
    }
#endif
    while (s.startsWith('.')) {
        s.remove(0, 1);
    }
    s = s.trimmed();
    if (s.endsWith(".md", Qt::CaseInsensitive)) {
        s.chop(3);
        s = s.trimmed();
    } else if (s.endsWith(".txt", Qt::CaseInsensitive)) {
        s.chop(4);
        s = s.trimmed();
    }
#ifdef Q_OS_WIN
    while (s.endsWith('.') || s.endsWith(' ')) {
        s.chop(1);
    }
#endif
    return s;
}

QString makeTimestampPrefix() {
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HHmmss_"));
}

QString extractTimestampPrefix(const QString &filePath) {
    static const QRegularExpression kPrefixRe(QStringLiteral("^(\\d{4}-\\d{2}-\\d{2}_\\d{6}_)"));
    QString base = QFileInfo(filePath).completeBaseName();
    QRegularExpressionMatch m = kPrefixRe.match(base);
    return m.hasMatch() ? m.captured(1) : QString();
}

QString extractDisplayTitle(const QString &filePath) {
    QString base = QFileInfo(filePath).completeBaseName();
    QString prefix = extractTimestampPrefix(filePath);
    if (!prefix.isEmpty() && base.size() > prefix.size()) {
        return base.mid(prefix.size());
    }
    return base;
}

QString extractDateLabel(const QString &filePath) {
    QString prefix = extractTimestampPrefix(filePath);
    return (prefix.size() >= 10) ? prefix.left(10) : QString();
}

ThemeConfig loadThemeFromFile(const QString &path) {
    ThemeConfig t;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return t;
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return t;
    }
    QJsonObject root = doc.object();
    t.name = root["name"].toString(t.name);

    if (root["window"].isObject()) {
        QJsonObject w = root["window"].toObject();
        t.windowWidth = std::max(300, w["width"].toInt(t.windowWidth));
        t.windowHeight = std::max(240, w["height"].toInt(t.windowHeight));
        t.background = parseColor(w["background"].toString(), t.background);
        t.selectionBackground = parseColor(w["selection_background"].toString(), t.selectionBackground);
        t.selectionText = parseColor(w["selection_text"].toString(), t.selectionText);
        t.dividerColor = parseColor(w["divider"].toString(), t.dividerColor);
        t.scrollbarColor = parseColor(w["scrollbar"].toString(), t.scrollbarColor);
    }

    if (root["header"].isObject()) {
        QJsonObject h = root["header"].toObject();
        t.headerFontFamily = h["font_family"].toString(t.headerFontFamily);
        t.headerFontSize = std::clamp(h["font_size"].toInt(t.headerFontSize), 8, 48);
        t.headerFontWeight = parseFontWeight(h["font_weight"].toString(), t.headerFontWeight);
        t.activeTabColor = parseColor(h["active_tab_color"].toString(), t.activeTabColor);
        t.inactiveTabColor = parseColor(h["inactive_tab_color"].toString(), t.inactiveTabColor);
        t.hoverTabColor = parseColor(h["hover_tab_color"].toString(), t.hoverTabColor);
        t.plusColor = parseColor(h["plus_color"].toString(), t.plusColor);
        t.plusHoverColor = parseColor(h["plus_hover_color"].toString(), t.plusHoverColor);
    }

    if (root["editor"].isObject()) {
        QJsonObject e = root["editor"].toObject();
        t.editorFontFamily = e["font_family"].toString(t.editorFontFamily);
        t.editorFontSize = std::clamp(e["font_size"].toInt(t.editorFontSize), 8, 72);
        t.editorFontWeight = parseFontWeight(e["font_weight"].toString(), t.editorFontWeight);
    }

    if (root["footer"].isObject()) {
        QJsonObject f = root["footer"].toObject();
        t.activeToolColor = parseColor(f["active_tool_color"].toString(), t.activeToolColor);
    }
    if (root.contains("active_tool_color")) {
        t.activeToolColor = parseColor(root["active_tool_color"].toString(), t.activeToolColor);
    }

    if (root["text_colors"].isArray()) {
        QJsonArray arr = root["text_colors"].toArray();
        for (int i = 0; i < std::min<int>(4, arr.size()); ++i) {
            t.textColors[i] = parseColor(arr[i].toString(), t.textColors[i]);
        }
    }

    return t;
}

AppConfig loadAppConfig(const QString &explicitConfigPath, const QString &themeOverride) {
    AppConfig cfg;

    QStringList candidates;
    if (!explicitConfigPath.isEmpty()) {
        candidates << expandTilde(explicitConfigPath);
    }
    QString envCfg = qEnvironmentVariable("MIMENOTES_CONFIG");
    if (envCfg.isEmpty()) {
        envCfg = qEnvironmentVariable("NOTES_CONFIG");
    }
    if (!envCfg.isEmpty()) {
        candidates << expandTilde(envCfg);
    }
    const QString userCfgDir = userConfigDirectory();
    candidates << QDir::current().filePath("config.json");
    candidates << QDir(QCoreApplication::applicationDirPath()).filePath("config.json");
    candidates << QDir(userCfgDir).filePath("config.json");
    candidates << QDir::home().filePath(".config/mimenotes/config.json");
    candidates << QDir::home().filePath(".config/notes/config.json");

    for (const QString &cand : candidates) {
        if (QFileInfo::exists(cand)) {
            cfg.configFilePath = QFileInfo(cand).absoluteFilePath();
            break;
        }
    }

    if (cfg.configFilePath.isEmpty()) {
        bootstrapUserConfigIfMissing();
        QString bootstrapped = QDir(userCfgDir).filePath("config.json");
        if (QFileInfo::exists(bootstrapped)) {
            cfg.configFilePath = QFileInfo(bootstrapped).absoluteFilePath();
        } else if (QFile::exists(QStringLiteral(":/config.json"))) {
            cfg.configFilePath = QStringLiteral(":/config.json");
        }
    }

    int configDefaultFontSize = -1;
    QColor configActiveToolColor;
    if (!cfg.configFilePath.isEmpty()) {
        if (cfg.configFilePath.startsWith(QLatin1String(":/"))) {
            cfg.themesDirPath = QDir(userCfgDir).filePath("themes");
        } else {
            cfg.themesDirPath = QFileInfo(cfg.configFilePath).absoluteDir().filePath("themes");
        }
        QFile file(cfg.configFilePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            if (doc.isObject()) {
                QJsonObject root = doc.object();
                cfg.themeName = root["theme"].toString(cfg.themeName);
                if (root.contains("default_font_size")) {
                    configDefaultFontSize = std::clamp(root["default_font_size"].toInt(16), 8, 72);
                }
                if (root.contains("font_size_step")) {
                    cfg.keys.fontSizeStep = std::clamp(root["font_size_step"].toInt(4), 1, 24);
                }
                if (root.contains("active_tool_color")) {
                    configActiveToolColor = parseColor(root["active_tool_color"].toString(), QColor());
                }
                cfg.notesDir = resolveNotesDirectory(root["notes_dir"].toString());

                if (root["keybindings"].isObject()) {
                    QJsonObject kb = root["keybindings"].toObject();
                    cfg.keys.newTab = kb["new_tab"].toString(cfg.keys.newTab);
                    cfg.keys.newTabAlt = kb["new_tab_alt"].toString(cfg.keys.newTabAlt);
                    cfg.keys.closeTab = kb["close_tab"].toString(cfg.keys.closeTab);
                    cfg.keys.reopenClosedTab = kb["reopen_closed_tab"].toString(cfg.keys.reopenClosedTab);
                    cfg.keys.save = kb["save"].toString(cfg.keys.save);
                    cfg.keys.renameTab = kb["rename_tab"].toString(cfg.keys.renameTab);
                    cfg.keys.renameTabAlt = kb["rename_tab_alt"].toString(cfg.keys.renameTabAlt);
                    cfg.keys.nextTab = kb["next_tab"].toString(cfg.keys.nextTab);
                    cfg.keys.nextTabAlt = kb["next_tab_alt"].toString(cfg.keys.nextTabAlt);
                    cfg.keys.prevTab = kb["prev_tab"].toString(cfg.keys.prevTab);
                    cfg.keys.prevTabAlt = kb["prev_tab_alt"].toString(cfg.keys.prevTabAlt);
                    cfg.keys.zoomIn = kb["zoom_in"].toString(cfg.keys.zoomIn);
                    cfg.keys.zoomOut = kb["zoom_out"].toString(cfg.keys.zoomOut);
                    cfg.keys.zoomReset = kb["zoom_reset"].toString(cfg.keys.zoomReset);

                    QString divTrig = kb["divider_trigger"].toString(cfg.keys.dividerTrigger);
                    if (divTrig.size() >= 2) {
                        cfg.keys.dividerTrigger = divTrig;
                    }

                    QString leadTrig = kb["leader_trigger"].toString(
                        kb["color_mode_trigger"].toString(cfg.keys.leaderTrigger));
                    if (leadTrig.size() == 2) {
                        cfg.keys.leaderTrigger = leadTrig;
                    }
                    int leadTimeout = kb["leader_timeout_ms"].toInt(
                        kb["color_mode_timeout_ms"].toInt(static_cast<int>(cfg.keys.leaderTimeoutMs)));
                    cfg.keys.leaderTimeoutMs = std::clamp<qint64>(leadTimeout, 80, 2000);

                    if (kb["color_keys"].isArray()) {
                        QJsonArray ck = kb["color_keys"].toArray();
                        for (int i = 0; i < std::min<int>(4, ck.size()); ++i) {
                            QString k = ck[i].toString();
                            if (!k.isEmpty()) {
                                cfg.keys.colorKeys[i] = k;
                            }
                        }
                    }

                    if (kb["format_keys"].isArray()) {
                        QJsonArray fk = kb["format_keys"].toArray();
                        for (int i = 0; i < std::min<int>(4, fk.size()); ++i) {
                            QString k = fk[i].toString();
                            if (!k.isEmpty()) {
                                cfg.keys.formatKeys[i] = k;
                            }
                        }
                    }

                    if (kb.contains("tab_leader_trigger") || kb.contains("new_tab_trigger")) {
                        QString ntTrig = kb["tab_leader_trigger"].toString(
                            kb["new_tab_trigger"].toString());
                        if (ntTrig.isEmpty() || ntTrig.size() == 2) {
                            cfg.keys.newTabTrigger = ntTrig;
                        }
                    }
                    int ntTimeout = kb["tab_leader_timeout_ms"].toInt(
                        kb["new_tab_timeout_ms"].toInt(static_cast<int>(cfg.keys.newTabTimeoutMs)));
                    cfg.keys.newTabTimeoutMs = std::clamp<qint64>(ntTimeout, 80, 2000);

                    QString dlTrig = kb["delete_line_trigger"].toString(cfg.keys.deleteLineTrigger);
                    if (dlTrig.size() == 2) {
                        cfg.keys.deleteLineTrigger = dlTrig;
                    }
                    int dlTimeout = kb["delete_line_timeout_ms"].toInt(static_cast<int>(cfg.keys.deleteLineTimeoutMs));
                    cfg.keys.deleteLineTimeoutMs = std::clamp<qint64>(dlTimeout, 80, 2000);

                    QString srchTrig = kb["search_trigger"].toString(cfg.keys.searchTrigger);
                    if (srchTrig.size() == 2) {
                        cfg.keys.searchTrigger = srchTrig;
                    }
                    int srchTimeout = kb["search_timeout_ms"].toInt(static_cast<int>(cfg.keys.searchTimeoutMs));
                    cfg.keys.searchTimeoutMs = std::clamp<qint64>(srchTimeout, 80, 2000);

                    QString frTrig = kb["find_replace_trigger"].toString(cfg.keys.findReplaceTrigger);
                    if (frTrig.size() == 2) {
                        cfg.keys.findReplaceTrigger = frTrig;
                    }
                    int frTimeout = kb["find_replace_timeout_ms"].toInt(static_cast<int>(cfg.keys.findReplaceTimeoutMs));
                    cfg.keys.findReplaceTimeoutMs = std::clamp<qint64>(frTimeout, 80, 2000);
                    cfg.keys.findReplaceAlt = kb["find_replace_alt"].toString(cfg.keys.findReplaceAlt);

                    QString rstKey = kb["reset_format_key"].toString(cfg.keys.resetFormatKey);
                    if (!rstKey.isEmpty()) {
                        cfg.keys.resetFormatKey = rstKey;
                    }

                    QString hlKey = kb["highlight_mode_key"].toString(cfg.keys.highlightModeKey);
                    if (!hlKey.isEmpty()) {
                        cfg.keys.highlightModeKey = hlKey;
                    }

                    QString lnKey = kb["line_numbers_key"].toString(cfg.keys.lineNumbersKey);
                    if (!lnKey.isEmpty()) {
                        cfg.keys.lineNumbersKey = lnKey;
                    }
                }
            }
        }
    } else {
        cfg.themesDirPath = QDir(QCoreApplication::applicationDirPath()).filePath("themes");
    }

    if (!themeOverride.trimmed().isEmpty()) {
        cfg.themeName = themeOverride.trimmed();
    }

    QString themeNameClean = cfg.themeName;
    if (themeNameClean.endsWith(".json", Qt::CaseInsensitive)) {
        themeNameClean.chop(5);
    }

    QStringList themeCandidates;
    if (!cfg.themesDirPath.isEmpty()) {
        themeCandidates << QDir(cfg.themesDirPath).filePath(themeNameClean + ".json");
    }
    themeCandidates << QDir::current().filePath("themes/" + themeNameClean + ".json");
    themeCandidates << QDir(QCoreApplication::applicationDirPath()).filePath("themes/" + themeNameClean + ".json");
    themeCandidates << QDir(userCfgDir).filePath("themes/" + themeNameClean + ".json");
    themeCandidates << QDir::home().filePath(".config/mimenotes/themes/" + themeNameClean + ".json");
    themeCandidates << QDir::home().filePath(".config/notes/themes/" + themeNameClean + ".json");
    themeCandidates << (QStringLiteral(":/themes/") + themeNameClean + QStringLiteral(".json"));

    for (const QString &tc : themeCandidates) {
        if (QFileInfo::exists(tc)) {
            cfg.themeFilePath = tc.startsWith(QLatin1String(":/")) ? tc : QFileInfo(tc).absoluteFilePath();
            cfg.theme = loadThemeFromFile(cfg.themeFilePath);
            break;
        }
    }

    if (configDefaultFontSize > 0) {
        cfg.theme.editorFontSize = configDefaultFontSize;
    }
    if (configActiveToolColor.isValid()) {
        cfg.theme.activeToolColor = configActiveToolColor;
    }

    return cfg;
}

// Markdown notepad view supporting:
// - per-character colors from the 4 theme colors ('jj' + 'j'/'k'/'l'/';' or bottom-right dots)
// - per-character bold, italic, and +/-2px font size ('ff' + 'a'/'s'/'d'/'f' or bottom-left icons)
// - automatic horizontal dividers when the user types the divider trigger (default "---")
class NoteEditor : public QTextEdit {
public:
    explicit NoteEditor(const ThemeConfig &theme,
                        const KeybindingsConfig &keys,
                        QWidget *parent = nullptr)
        : QTextEdit(parent),
          theme_(theme),
          keys_(keys),
          activeColor_(theme.textColors[0]),
          activeColorIndex_(0),
          activeFontSize_(theme.editorFontSize) {
        setFrameStyle(QFrame::NoFrame);
        setAcceptRichText(false);
        document()->setDocumentMargin(0);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setAttribute(Qt::WA_InputMethodEnabled, true);
#ifdef Q_OS_ANDROID
        // Prevent Android virtual keyboards from buffering text in an invisible
        // preedit/composing state until Space/Enter; commit characters live.
        setInputMethodHints(Qt::ImhMultiLine | Qt::ImhNoPredictiveText);
#endif

        applyThemeStyle();
        applyTypingFormatToCursor();

        lineNumberArea_ = new LineNumberArea(this);
        lineNumberArea_->hide();

        connect(document(), &QTextDocument::blockCountChanged, this, [this](int) {
            if (showLineNumbers_) {
                updateLineNumberAreaWidth();
            }
        });
        connect(document()->documentLayout(), &QAbstractTextDocumentLayout::update, this, [this](const QRectF &) {
            if (showLineNumbers_ && lineNumberArea_) {
                lineNumberArea_->update();
            }
        });
        connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this](const QSizeF &) {
            if (showLineNumbers_) {
                updateLineNumberAreaWidth();
            }
        });
        connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
            if (showLineNumbers_ && lineNumberArea_) {
                lineNumberArea_->update();
            }
        });

        pendingDeleteLineTimer_ = new QTimer(this);
        pendingDeleteLineTimer_->setSingleShot(true);
        connect(pendingDeleteLineTimer_, &QTimer::timeout, this, [this]() {
            if (!pendingDeleteLineKey_) {
                return;
            }
            pendingDeleteLineKey_ = false;
            setLeaderMode(false);
            if (pendingDeleteLineFmtAction_ == 2) {
                toggleBulletList();
            }
            pendingDeleteLineFmtAction_ = -1;
        });

        connect(this, &QTextEdit::cursorPositionChanged, this, [this]() {
            if (showLineNumbers_ && lineNumberArea_) {
                lineNumberArea_->update();
            }
            if (suppressCursorSync_) {
                return;
            }
            QTextCursor cur = textCursor();
            if (cur.hasSelection()) {
                if (onToolbarSyncNeeded) {
                    onToolbarSyncNeeded();
                }
                return;
            }
            QTextBlock blk = cur.block();
            if (!blk.isValid() || isDividerBlock(blk)) {
                return;
            }
            int blkPx = pixelSizeForTier(blockSizeTier(blk));
            if (activeFontSize_ != blkPx) {
                activeFontSize_ = blkPx;
                applyTypingFormatToCursor();
            }
            if (onToolbarSyncNeeded) {
                onToolbarSyncNeeded();
            }
        });
    }

    static constexpr int kSmallBlockProperty = QTextFormat::UserProperty + 1;
    static constexpr int kBlockquoteProperty = QTextFormat::UserProperty + 2;
    static constexpr int kTaskStateProperty  = QTextFormat::UserProperty + 3; // 0=none, 1=unchecked, 2=checked
    static constexpr int kInlineCodeProperty = QTextFormat::UserProperty + 4;
    static constexpr int kBulletProperty     = QTextFormat::UserProperty + 5;

    QColor inlineCodeBackground() const {
        return theme_.background.lightness() < 128
                   ? theme_.background.lighter(145)
                   : theme_.background.darker(108);
    }

    std::function<void(bool)> onLeaderModeChanged;
    std::function<void(bool)> onLineNumbersChanged;
    std::function<void()> onFormattingChanged;
    std::function<void()> onToolbarSyncNeeded;
    std::function<void()> onNewTabTriggered;
    std::function<void()> onPrevTabTriggered;
    std::function<void()> onNextTabTriggered;
    std::function<void()> onRenameTabTriggered;
    std::function<void()> onSearchTriggered;
    std::function<void()> onFindReplaceTriggered;

    QColor activeTypingColor() const { return activeColor_; }
    int activeTypingColorIndex() const { return activeColorIndex_; }
    bool isBoldActive() const { return activeBold_; }
    bool isItalicActive() const { return activeItalic_; }
    bool isHighlightMode() const { return highlightMode_; }
    bool isLineNumbersVisible() const { return showLineNumbers_; }
    bool isBulletActive() const {
        QTextBlock blk = textCursor().block();
        return blk.isValid() && !isDividerBlock(blk) && blk.blockFormat().boolProperty(kBulletProperty);
    }
    bool isCheckboxActive() const {
        QTextBlock blk = textCursor().block();
        return blk.isValid() && !isDividerBlock(blk) && blk.blockFormat().intProperty(kTaskStateProperty) > 0;
    }
    int activeFontSize() const { return activeFontSize_; }

    void toggleBulletList() {
        QTextCursor cursor = textCursor();
        int startPos = cursor.hasSelection() ? cursor.selectionStart() : cursor.position();
        int endPos = cursor.hasSelection() ? cursor.selectionEnd() : cursor.position();
        QTextBlock firstBlk = document()->findBlock(startPos);
        QTextBlock lastBlk = document()->findBlock(endPos);
        if (!firstBlk.isValid()) return;

        bool allBullets = true;
        bool anyValid = false;
        for (QTextBlock b = firstBlk; b.isValid(); b = b.next()) {
            if (!isDividerBlock(b)) {
                anyValid = true;
                if (!b.blockFormat().boolProperty(kBulletProperty)) {
                    allBullets = false;
                }
            }
            if (b == lastBlk) break;
        }
        if (!anyValid) return;

        bool enable = !allBullets;
        suppressCursorSync_ = true;
        cursor.beginEditBlock();
        for (QTextBlock b = firstBlk; b.isValid(); b = b.next()) {
            if (!isDividerBlock(b)) {
                QTextCursor bc(b);
                QTextBlockFormat bfmt = b.blockFormat();
                bfmt.setProperty(kBulletProperty, enable);
                if (enable) {
                    bfmt.setProperty(kTaskStateProperty, 0);
                    bfmt.setProperty(kBlockquoteProperty, false);
                    bfmt.setLeftMargin(18);
                } else {
                    bfmt.setLeftMargin(0);
                }
                bc.setBlockFormat(bfmt);
            }
            if (b == lastBlk) break;
        }
        cursor.endEditBlock();
        suppressCursorSync_ = false;
        viewport()->update();
        if (onToolbarSyncNeeded) {
            onToolbarSyncNeeded();
        }
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void toggleCheckboxList() {
        QTextCursor cursor = textCursor();
        int startPos = cursor.hasSelection() ? cursor.selectionStart() : cursor.position();
        int endPos = cursor.hasSelection() ? cursor.selectionEnd() : cursor.position();
        QTextBlock firstBlk = document()->findBlock(startPos);
        QTextBlock lastBlk = document()->findBlock(endPos);
        if (!firstBlk.isValid()) return;

        bool allTasks = true;
        bool anyValid = false;
        for (QTextBlock b = firstBlk; b.isValid(); b = b.next()) {
            if (!isDividerBlock(b)) {
                anyValid = true;
                if (b.blockFormat().intProperty(kTaskStateProperty) <= 0) {
                    allTasks = false;
                }
            }
            if (b == lastBlk) break;
        }
        if (!anyValid) return;

        bool enable = !allTasks;
        suppressCursorSync_ = true;
        cursor.beginEditBlock();
        for (QTextBlock b = firstBlk; b.isValid(); b = b.next()) {
            if (!isDividerBlock(b)) {
                QTextCursor bc(b);
                QTextBlockFormat bfmt = b.blockFormat();
                if (enable) {
                    int prevState = bfmt.intProperty(kTaskStateProperty);
                    bfmt.setProperty(kTaskStateProperty, prevState > 0 ? prevState : 1);
                    bfmt.setProperty(kBulletProperty, false);
                    bfmt.setProperty(kBlockquoteProperty, false);
                    bfmt.setLeftMargin(22);
                } else {
                    bfmt.setProperty(kTaskStateProperty, 0);
                    bfmt.setLeftMargin(0);
                }
                bc.setBlockFormat(bfmt);
            }
            if (b == lastBlk) break;
        }
        cursor.endEditBlock();
        suppressCursorSync_ = false;
        viewport()->update();
        if (onToolbarSyncNeeded) {
            onToolbarSyncNeeded();
        }
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void setLineNumbersVisible(bool visible, bool notify = false) {
        if (showLineNumbers_ == visible) {
            updateLineNumberAreaWidth();
            return;
        }
        showLineNumbers_ = visible;
        updateLineNumberAreaWidth();
        viewport()->update();
        if (notify && onLineNumbersChanged) {
            onLineNumbersChanged(showLineNumbers_);
        }
    }

    void toggleLineNumbers() {
        setLineNumbersVisible(!showLineNumbers_, true);
    }

    QList<QPair<int, int>> findAllMatches(const QString &needle) const {
        QList<QPair<int, int>> matches;
        if (needle.isEmpty()) {
            return matches;
        }

        // Tokenize needle into literal segments and unescaped '*' wildcards (supports '\*' for literal '*')
        struct Token {
            bool isWildcard = false;
            QString literal;
        };
        QList<Token> tokens;
        bool hasWildcard = false;
        bool hasLiteral = false;
        bool hasUpper = false;

        for (int i = 0; i < needle.size(); ++i) {
            QChar ch = needle.at(i);
            if (ch == QLatin1Char('\\') && i + 1 < needle.size() && needle.at(i + 1) == QLatin1Char('*')) {
                QChar lit = QLatin1Char('*');
                if (tokens.isEmpty() || tokens.back().isWildcard) {
                    tokens.append(Token{false, QString(lit)});
                } else {
                    tokens.back().literal.append(lit);
                }
                hasLiteral = true;
                ++i;
                continue;
            }
            if (ch == QLatin1Char('*')) {
                hasWildcard = true;
                if (tokens.isEmpty() || !tokens.back().isWildcard) {
                    tokens.append(Token{true, {}});
                }
                continue;
            }
            if (ch.isUpper()) {
                hasUpper = true;
            }
            if (tokens.isEmpty() || tokens.back().isWildcard) {
                tokens.append(Token{false, QString(ch)});
            } else {
                tokens.back().literal.append(ch);
            }
            hasLiteral = true;
        }

        if (!hasLiteral) {
            return matches;
        }

        if (!hasWildcard) {
            const QString &lit = tokens.first().literal;
            Qt::CaseSensitivity cs = hasUpper ? Qt::CaseSensitive : Qt::CaseInsensitive;
            QTextBlock blk = document()->begin();
            while (blk.isValid()) {
                if (!isDividerBlock(blk)) {
                    QString txt = blk.text();
                    int from = 0;
                    while (from <= txt.size() - lit.size()) {
                        int idx = txt.indexOf(lit, from, cs);
                        if (idx < 0) break;
                        matches.append({blk.position() + idx, lit.size()});
                        from = idx + lit.size();
                    }
                }
                blk = blk.next();
            }
            return matches;
        }

        QString pattern;
        for (int i = 0; i < tokens.size(); ++i) {
            if (!tokens[i].isWildcard) {
                pattern.append(QRegularExpression::escape(tokens[i].literal));
            } else if (i == 0) {
                bool nextIsSpace = (i + 1 < tokens.size() && !tokens[i + 1].literal.isEmpty() &&
                                    tokens[i + 1].literal.at(0).isSpace());
                pattern.append(nextIsSpace ? QStringLiteral(".*?") : QStringLiteral("\\w*"));
            } else if (i == tokens.size() - 1) {
                bool prevIsSpace = (i > 0 && !tokens[i - 1].literal.isEmpty() &&
                                    tokens[i - 1].literal.back().isSpace());
                pattern.append(prevIsSpace ? QStringLiteral(".*") : QStringLiteral("\\w*"));
            } else {
                pattern.append(QStringLiteral(".*?"));
            }
        }

        QRegularExpression::PatternOptions opts = QRegularExpression::NoPatternOption;
        if (!hasUpper) {
            opts |= QRegularExpression::CaseInsensitiveOption;
        }
        QRegularExpression re(pattern, opts);
        if (!re.isValid()) {
            return matches;
        }

        QTextBlock blk = document()->begin();
        while (blk.isValid()) {
            if (!isDividerBlock(blk)) {
                QString txt = blk.text();
                auto it = re.globalMatch(txt);
                while (it.hasNext()) {
                    QRegularExpressionMatch m = it.next();
                    if (m.capturedLength() > 0) {
                        matches.append({blk.position() + m.capturedStart(), m.capturedLength()});
                    }
                }
            }
            blk = blk.next();
        }
        return matches;
    }

    int updateSearchHighlights(const QString &needle, int activeIdx = 0) {
        QList<QPair<int, int>> matches = findAllMatches(needle);
        QList<QTextEdit::ExtraSelection> selections;
        if (matches.isEmpty()) {
            setExtraSelections(selections);
            return 0;
        }

        int count = matches.size();
        int clampedIdx = ((activeIdx % count) + count) % count;

        QColor passiveBg = theme_.activeToolColor;
        passiveBg.setAlpha(theme_.background.lightness() < 128 ? 72 : 90);
        QColor activeBg = theme_.activeToolColor;
        QColor activeFg = contrastTextColor(activeBg);

        selections.reserve(count);
        for (int i = 0; i < count; ++i) {
            QTextEdit::ExtraSelection sel;
            QTextCursor c(document());
            c.setPosition(matches[i].first);
            c.setPosition(matches[i].first + matches[i].second, QTextCursor::KeepAnchor);
            sel.cursor = c;
            if (i == clampedIdx) {
                sel.format.setBackground(activeBg);
                sel.format.setForeground(activeFg);
            } else {
                sel.format.setBackground(passiveBg);
            }
            selections.append(sel);
        }
        setExtraSelections(selections);

        // Scroll active match into view cleanly without stealing focus
        QTextCursor viewCur(document());
        viewCur.setPosition(matches[clampedIdx].first);
        viewCur.setPosition(matches[clampedIdx].first + matches[clampedIdx].second, QTextCursor::KeepAnchor);
        QRect matchRect = cursorRect(viewCur);
        if (matchRect.top() < 0 || matchRect.bottom() > viewport()->height()) {
            QTextCursor prevCur = textCursor();
            suppressCursorSync_ = true;
            setTextCursor(viewCur);
            ensureCursorVisible();
            setTextCursor(prevCur);
            suppressCursorSync_ = false;
        }
        return count;
    }

    void focusSearchMatch(const QString &needle, int activeIdx) {
        QList<QPair<int, int>> matches = findAllMatches(needle);
        if (matches.isEmpty()) return;
        int count = matches.size();
        int clampedIdx = ((activeIdx % count) + count) % count;
        QTextCursor c(document());
        c.setPosition(matches[clampedIdx].first);
        c.setPosition(matches[clampedIdx].first + matches[clampedIdx].second, QTextCursor::KeepAnchor);
        setTextCursor(c);
        ensureCursorVisible();
    }

    void clearSearchHighlights() {
        setExtraSelections({});
    }

    int replaceAllOccurrences(const QString &needle, const QString &replacement) {
        QList<QPair<int, int>> matches = findAllMatches(needle);
        if (matches.isEmpty()) {
            clearSearchHighlights();
            return 0;
        }

        suppressCursorSync_ = true;
        QTextCursor c(document());
        c.beginEditBlock();
        for (int i = matches.size() - 1; i >= 0; --i) {
            int pos = matches[i].first;
            int len = matches[i].second;
            c.setPosition(pos);
            c.setPosition(pos + 1, QTextCursor::KeepAnchor);
            QTextCharFormat preservedFmt = c.charFormat();
            c.setPosition(pos);
            c.setPosition(pos + len, QTextCursor::KeepAnchor);
            c.insertText(replacement, preservedFmt);
        }
        c.endEditBlock();
        suppressCursorSync_ = false;

        clearSearchHighlights();
        if (onFormattingChanged) {
            onFormattingChanged();
        }
        return matches.size();
    }

    bool toggleTaskByMatch(const QString &needle, int targetIndex = 0) {
        int matched = 0;
        QTextBlock blk = document()->begin();
        while (blk.isValid()) {
            int taskState = blk.blockFormat().intProperty(kTaskStateProperty);
            if ((taskState == 1 || taskState == 2) &&
                (needle.isEmpty() || blk.text().contains(needle, Qt::CaseInsensitive))) {
                if (matched == targetIndex) {
                    QTextCursor bc(blk);
                    QRect r = cursorRect(bc);
                    QPointF pt(8.0, static_cast<qreal>(r.center().y()));
                    QPointF globalPt = viewport()->mapToGlobal(pt.toPoint());
                    QMouseEvent press(QEvent::MouseButtonPress, pt, globalPt,
                                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent release(QEvent::MouseButtonRelease, pt, globalPt,
                                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    mousePressEvent(&press);
                    mouseReleaseEvent(&release);
                    return true;
                }
                ++matched;
            }
            blk = blk.next();
        }
        return false;
    }

    void forceFullUpdate() {
        update();
        if (viewport()) {
            viewport()->update();
        }
        if (lineNumberArea_ && lineNumberArea_->isVisible()) {
            lineNumberArea_->update();
        }
    }

    int pixelSizeForTier(int tier) const {
        int clamped = std::clamp(tier, -1, 3);
        return std::clamp(theme_.editorFontSize + clamped * keys_.fontSizeStep, 10, 72);
    }

    int blockSizeTier(const QTextBlock &block) const {
        if (!block.isValid()) {
            return 0;
        }
        QTextBlockFormat bfmt = block.blockFormat();
        int h = bfmt.headingLevel();
        if (h == 1) return 3; // #
        if (h == 2) return 2; // ##
        if (h == 3) return 1; // ###
        if (h > 3) return 1;
        if (bfmt.boolProperty(kSmallBlockProperty)) {
            return -1; // <small>
        }
        return 0;
    }

    void updateConfig(const ThemeConfig &newTheme, const KeybindingsConfig &newKeys) {
        std::array<QColor, 4> oldPalette = theme_.textColors;
        theme_ = newTheme;
        keys_ = newKeys;
        applyThemeStyle();

        suppressCursorSync_ = true;

        // Remap existing styled text spans and heading sizes
        QTextBlock block = document()->begin();
        QTextCursor cursor(document());
        while (block.isValid()) {
            if (!isDividerBlock(block)) {
                int tier = blockSizeTier(block);
                int tierPx = pixelSizeForTier(tier);
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    QTextFragment frag = it.fragment();
                    if (!frag.isValid()) continue;
                    QTextCharFormat curFmt = frag.charFormat();
                    QFont curFont = curFmt.font();
                    bool b = curFont.weight() >= QFont::Bold;
                    bool itl = curFont.italic();
                    int px = (tier != 0) ? tierPx
                                         : (curFont.pixelSize() > 0 ? curFont.pixelSize() : theme_.editorFontSize);

                    cursor.setPosition(frag.position());
                    cursor.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
                    QTextCharFormat fmt;
                    if (curFmt.boolProperty(kInlineCodeProperty)) {
                        fmt.setBackground(inlineCodeBackground());
                        fmt.setForeground(theme_.textColors[0]);
                        fmt.setProperty(kInlineCodeProperty, true);
                        fmt.setFont(makeFontWithFallback(
                            QStringLiteral("JetBrainsMono Nerd Font"),
                            std::max(10, px - 1),
                            b ? QFont::Bold : QFont::Normal,
                            itl));
                    } else {
                        if (curFmt.background().style() != Qt::NoBrush &&
                            curFmt.background().color().isValid() &&
                            curFmt.background().color().alpha() > 0) {
                            QColor bgCol = curFmt.background().color();
                            int bgSlot = matchColorSlot(bgCol, oldPalette);
                            QColor mappedBg = (bgSlot >= 0) ? theme_.textColors[bgSlot] : bgCol;
                            fmt.setBackground(mappedBg);
                            fmt.setForeground(contrastTextColor(mappedBg));
                        } else {
                            QColor fragCol = curFmt.foreground().color();
                            int slot = matchColorSlot(fragCol, oldPalette);
                            fmt.setBackground(Qt::NoBrush);
                            fmt.setForeground(slot >= 0 ? theme_.textColors[slot] : fragCol);
                        }
                        fmt.setFont(makeFontWithFallback(
                            theme_.editorFontFamily,
                            px,
                            b ? QFont::Bold : theme_.editorFontWeight,
                            itl));
                    }
                    cursor.mergeCharFormat(fmt);
                }
            }
            block = block.next();
        }

        if (activeColorIndex_ >= 0 && activeColorIndex_ < 4) {
            activeColor_ = theme_.textColors[activeColorIndex_];
        }
        activeFontSize_ = pixelSizeForTier(blockSizeTier(textCursor().block()));
        formatExistingDividers();
        applyTypingFormatToCursor();
        suppressCursorSync_ = false;
        updateLineNumberAreaWidth();
        viewport()->update();
    }

    void setActiveTypingColorSlot(int slotIndex, bool applyToSelection = true) {
        int clamped = std::clamp(slotIndex, 0, 3);
        activeColorIndex_ = clamped;
        setActiveTypingColor(theme_.textColors[clamped], applyToSelection);
    }

    void setActiveTypingColor(const QColor &color, bool applyToSelection = true) {
        activeColor_ = color;
        int slot = matchColorSlot(color, theme_.textColors);
        if (slot >= 0) {
            activeColorIndex_ = slot;
        }
        QTextCursor cursor = textCursor();
        if (applyToSelection && cursor.hasSelection()) {
            QTextCharFormat fmt;
            if (highlightMode_) {
                fmt.setBackground(activeColor_);
                fmt.setForeground(contrastTextColor(activeColor_));
            } else {
                fmt.setBackground(Qt::NoBrush);
                fmt.setForeground(activeColor_);
            }
            cursor.mergeCharFormat(fmt);
            formatExistingDividers();
        }
        applyTypingFormatToCursor();
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void setFormattingState(bool bold, bool italic, int fontSize, bool highlight = false) {
        activeBold_ = bold;
        activeItalic_ = italic;
        activeFontSize_ = std::clamp(fontSize, 8, 72);
        highlightMode_ = highlight;
        applyTypingFormatToCursor();
    }

    void toggleHighlightMode() {
        highlightMode_ = !highlightMode_;
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            QTextCharFormat fmt;
            if (highlightMode_) {
                fmt.setBackground(activeColor_);
                fmt.setForeground(contrastTextColor(activeColor_));
            } else {
                fmt.setBackground(Qt::NoBrush);
                fmt.setForeground(activeColor_);
            }
            cursor.mergeCharFormat(fmt);
            formatExistingDividers();
        }
        applyTypingFormatToCursor();
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void toggleBold() {
        activeBold_ = !activeBold_;
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            applySpanFontOverride(cursor, [this](bool &, bool &b, int &) {
                b = activeBold_;
            });
        }
        applyTypingFormatToCursor();
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void toggleItalic() {
        activeItalic_ = !activeItalic_;
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            applySpanFontOverride(cursor, [this](bool &itl, bool &, int &) {
                itl = activeItalic_;
            });
        }
        applyTypingFormatToCursor();
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void stepHeadingTier(int deltaTier) {
        if (deltaTier == 0) {
            return;
        }
        QTextCursor cursor = textCursor();
        int selStart = cursor.hasSelection() ? cursor.selectionStart() : cursor.position();
        int selEnd = cursor.hasSelection() ? cursor.selectionEnd() : cursor.position();

        QTextBlock startBlk = document()->findBlock(selStart);
        QTextBlock endBlk = document()->findBlock(selEnd);
        if (cursor.hasSelection() && endBlk.isValid() && selEnd == endBlk.position() && endBlk != startBlk) {
            endBlk = endBlk.previous();
        }

        suppressCursorSync_ = true;
        QTextCursor editCursor(document());
        editCursor.beginEditBlock();
        int lastTier = blockSizeTier(startBlk);
        QTextBlock blk = startBlk;
        while (blk.isValid()) {
            if (!isDividerBlock(blk)) {
                int newTier = std::clamp(blockSizeTier(blk) + deltaTier, -1, 3);
                applyTierToBlock(blk, newTier);
                lastTier = newTier;
            }
            if (blk == endBlk) {
                break;
            }
            blk = blk.next();
        }
        editCursor.endEditBlock();
        activeFontSize_ = pixelSizeForTier(lastTier);
        applyTypingFormatToCursor();
        suppressCursorSync_ = false;
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void resetHeadingTier() {
        QTextCursor cursor = textCursor();
        int selStart = cursor.hasSelection() ? cursor.selectionStart() : cursor.position();
        int selEnd = cursor.hasSelection() ? cursor.selectionEnd() : cursor.position();

        QTextBlock startBlk = document()->findBlock(selStart);
        QTextBlock endBlk = document()->findBlock(selEnd);
        if (cursor.hasSelection() && endBlk.isValid() && selEnd == endBlk.position() && endBlk != startBlk) {
            endBlk = endBlk.previous();
        }

        suppressCursorSync_ = true;
        QTextCursor editCursor(document());
        editCursor.beginEditBlock();
        QTextBlock blk = startBlk;
        while (blk.isValid()) {
            if (!isDividerBlock(blk)) {
                applyTierToBlock(blk, 0);
            }
            if (blk == endBlk) {
                break;
            }
            blk = blk.next();
        }
        editCursor.endEditBlock();
        activeFontSize_ = pixelSizeForTier(0);
        applyTypingFormatToCursor();
        suppressCursorSync_ = false;
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void adjustTypingFontSize(int deltaPx) {
        if (deltaPx > 0) {
            stepHeadingTier(1);
        } else if (deltaPx < 0) {
            stepHeadingTier(-1);
        } else {
            resetHeadingTier();
        }
    }

    void resetFormatting() {
        activeColorIndex_ = 0;
        activeColor_ = theme_.textColors[0];
        activeBold_ = false;
        activeItalic_ = false;
        highlightMode_ = false;
        activeFontSize_ = theme_.editorFontSize;

        suppressCursorSync_ = true;
        QTextCursor cursor = textCursor();
        if (cursor.hasSelection()) {
            int selStart = cursor.selectionStart();
            int selEnd = cursor.selectionEnd();
            QTextBlock startBlk = document()->findBlock(selStart);
            QTextBlock endBlk = document()->findBlock(selEnd);
            if (endBlk.isValid() && selEnd == endBlk.position() && endBlk != startBlk) {
                endBlk = endBlk.previous();
            }
            QTextCursor editCursor(document());
            editCursor.beginEditBlock();
            QTextBlock blk = startBlk;
            while (blk.isValid()) {
                if (!isDividerBlock(blk)) {
                    applyTierToBlock(blk, 0);
                }
                if (blk == endBlk) break;
                blk = blk.next();
            }
            QTextCharFormat fmt = currentTypingCharFormat();
            cursor.mergeCharFormat(fmt);
            editCursor.endEditBlock();
            formatExistingDividers();
        } else if (cursor.block().isValid() && !isDividerBlock(cursor.block()) && blockSizeTier(cursor.block()) != 0) {
            QTextCursor editCursor(document());
            editCursor.beginEditBlock();
            applyTierToBlock(cursor.block(), 0);
            editCursor.endEditBlock();
        }
        applyTypingFormatToCursor();
        suppressCursorSync_ = false;
        if (onFormattingChanged) {
            onFormattingChanged();
        }
    }

    void formatExistingDividers() {
        QTextBlock block = document()->begin();
        while (block.isValid()) {
            if (isDividerBlock(block)) {
                QTextCursor c(block);
                c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                QTextCharFormat fmt;
                fmt.setForeground(Qt::transparent);
                c.mergeCharFormat(fmt);
            }
            block = block.next();
        }
        viewport()->update();
    }

    QJsonArray exportStyleSpans() const {
        QJsonArray spans;
        QTextBlock block = document()->begin();
        while (block.isValid()) {
            if (isDividerBlock(block)) {
                block = block.next();
                continue;
            }
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                QTextFragment frag = it.fragment();
                if (!frag.isValid()) {
                    continue;
                }
                QTextCharFormat fmt = frag.charFormat();
                QColor col = fmt.foreground().color();
                if (!col.isValid() || col.alpha() == 0) {
                    col = theme_.textColors[0];
                }
                QFont f = fmt.font();
                bool bold = f.weight() >= QFont::Bold;
                bool italic = f.italic();
                int size = f.pixelSize() > 0 ? f.pixelSize() : theme_.editorFontSize;
                int slot = matchColorSlot(col, theme_.textColors);

                QJsonObject obj;
                obj["pos"] = frag.position();
                obj["len"] = frag.length();
                obj["color"] = col.name(QColor::HexRgb).toUpper();
                if (slot >= 0) {
                    obj["slot"] = slot;
                }
                if (fmt.background().style() != Qt::NoBrush) {
                    QColor bgCol = fmt.background().color();
                    if (bgCol.isValid() && bgCol.alpha() > 0) {
                        obj["bg"] = bgCol.name(QColor::HexRgb).toUpper();
                        int bgSlot = matchColorSlot(bgCol, theme_.textColors);
                        if (bgSlot >= 0) {
                            obj["bg_slot"] = bgSlot;
                        }
                    }
                }
                obj["bold"] = bold;
                obj["italic"] = italic;
                obj["size"] = size;
                spans.append(obj);
            }
            block = block.next();
        }
        return spans;
    }

    void importStyleSpans(const QJsonArray &spans) {
        QTextCursor cursor(document());
        int docLen = document()->characterCount();
        for (const QJsonValue &val : spans) {
            QJsonObject obj = val.toObject();
            int pos = obj["pos"].toInt();
            int len = obj["len"].toInt();
            int slot = obj.contains("slot") ? obj["slot"].toInt(-1) : -1;
            QColor col = (slot >= 0 && slot < 4)
                             ? theme_.textColors[slot]
                             : QColor(obj["color"].toString());
            if (!col.isValid() || pos < 0 || len <= 0 || pos >= docLen) {
                continue;
            }
            int end = std::min(pos + len, std::max(0, docLen - 1));
            if (end <= pos) {
                continue;
            }
            bool bold = obj["bold"].toBool(false);
            bool italic = obj["italic"].toBool(false);
            int size = std::clamp(obj["size"].toInt(theme_.editorFontSize), 8, 72);

            cursor.setPosition(pos);
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            QTextCharFormat fmt;
            if (obj.contains("bg") || obj.contains("bg_slot")) {
                int bgSlot = obj.contains("bg_slot") ? obj["bg_slot"].toInt(-1) : -1;
                QColor bgCol = (bgSlot >= 0 && bgSlot < 4)
                                   ? theme_.textColors[bgSlot]
                                   : QColor(obj["bg"].toString());
                if (bgCol.isValid()) {
                    fmt.setBackground(bgCol);
                    fmt.setForeground(contrastTextColor(bgCol));
                } else {
                    fmt.setForeground(col);
                }
            } else {
                fmt.setForeground(col);
            }
            fmt.setFont(makeFontWithFallback(
                theme_.editorFontFamily,
                size,
                bold ? QFont::Bold : theme_.editorFontWeight,
                italic));
            cursor.mergeCharFormat(fmt);
        }
        formatExistingDividers();
        applyTypingFormatToCursor();
    }

    QString exportMarkdown() const {
        struct MdRun {
            QString text;
            bool bold = false;
            bool italic = false;
            bool strike = false;
            bool isCode = false;
            QString anchorHref;
            QString fgHex; // empty => default theme text color
            QString bgHex; // empty => no highlight
        };

        auto escapeForMd = [](const QString &raw) -> QString {
            QString out;
            out.reserve(raw.size());
            for (int i = 0; i < raw.size(); ++i) {
                QChar ch = raw[i];
                if (ch == QLatin1Char('<') && i + 1 < raw.size() &&
                    (raw[i + 1].isLetter() || raw[i + 1] == QLatin1Char('/'))) {
                    out += QStringLiteral("&lt;");
                } else {
                    out += ch;
                }
            }
            return out;
        };

        auto formatStyledRuns = [&](const QList<MdRun> &runs, bool isHighlighted) -> QString {
            QString out;
            bool prevEndedWithStar = false;
            for (const MdRun &r : runs) {
                if (r.text.isEmpty()) {
                    continue;
                }
                if (r.isCode) {
                    QString codeText = r.text;
                    QString fence = codeText.contains(QLatin1Char('`'))
                                        ? QStringLiteral("``")
                                        : QStringLiteral("`");
                    out += fence + codeText + fence;
                    prevEndedWithStar = false;
                    continue;
                }

                // Keep leading/trailing whitespace outside Markdown delimiters
                int firstNonSpace = 0;
                while (firstNonSpace < r.text.size() && r.text[firstNonSpace].isSpace()) {
                    ++firstNonSpace;
                }
                int lastNonSpace = r.text.size() - 1;
                while (lastNonSpace >= firstNonSpace && r.text[lastNonSpace].isSpace()) {
                    --lastNonSpace;
                }

                if ((!r.bold && !r.italic && !r.strike && r.anchorHref.isEmpty()) ||
                    firstNonSpace > lastNonSpace) {
                    QString esc = escapeForMd(r.text);
                    out += esc;
                    prevEndedWithStar = esc.endsWith(QLatin1Char('*'));
                    Q_UNUSED(isHighlighted);
                    continue;
                }

                QString lead = escapeForMd(r.text.left(firstNonSpace));
                QString core = escapeForMd(r.text.mid(firstNonSpace, lastNonSpace - firstNonSpace + 1));
                QString trail = escapeForMd(r.text.mid(lastNonSpace + 1));

                QString formatted = core;
                bool endedWithStar = false;
                if (r.bold || r.italic) {
                    bool useHtmlTags = prevEndedWithStar && lead.isEmpty() && !r.strike && r.anchorHref.isEmpty();
                    if (useHtmlTags) {
                        if (r.bold && r.italic) {
                            formatted = QStringLiteral("<b><i>") + formatted + QStringLiteral("</i></b>");
                        } else if (r.bold) {
                            formatted = QStringLiteral("<b>") + formatted + QStringLiteral("</b>");
                        } else {
                            formatted = QStringLiteral("<i>") + formatted + QStringLiteral("</i>");
                        }
                    } else {
                        QString marker = (r.bold && r.italic)
                                             ? QStringLiteral("***")
                                             : (r.bold ? QStringLiteral("**") : QStringLiteral("*"));
                        formatted = marker + formatted + marker;
                        endedWithStar = true;
                    }
                }
                if (r.strike) {
                    formatted = QStringLiteral("~~") + formatted + QStringLiteral("~~");
                    endedWithStar = false;
                }
                if (!r.anchorHref.isEmpty()) {
                    formatted = QStringLiteral("[%1](%2)").arg(formatted, r.anchorHref);
                    endedWithStar = false;
                }

                out += lead + formatted + trail;
                prevEndedWithStar = endedWithStar && trail.isEmpty();
            }
            return out;
        };

        QStringList lines;
        QTextBlock block = document()->begin();
        const QRgb defaultRgb = theme_.textColors[0].rgb();

        while (block.isValid()) {
            if (isDividerBlock(block)) {
                lines.append(QStringLiteral("---"));
                block = block.next();
                continue;
            }

            QTextBlockFormat bfmt = block.blockFormat();
            int tier = blockSizeTier(block);
            bool isQuote = bfmt.boolProperty(kBlockquoteProperty);
            bool isBullet = bfmt.boolProperty(kBulletProperty);
            int taskState = bfmt.intProperty(kTaskStateProperty);

            QList<MdRun> runs;
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                QTextFragment frag = it.fragment();
                if (!frag.isValid()) continue;
                QString txt = frag.text();
                if (txt.isEmpty()) continue;

                QTextCharFormat fmt = frag.charFormat();
                QFont f = fmt.font();
                bool isCode = fmt.boolProperty(kInlineCodeProperty);
                bool bold = !isCode && (f.weight() >= QFont::Bold);
                bool italic = !isCode && f.italic();
                bool strike = !isCode && f.strikeOut();
                QString href = fmt.isAnchor() ? fmt.anchorHref().trimmed() : QString();

                QString bgHex;
                if (!isCode && fmt.background().style() != Qt::NoBrush) {
                    QColor bgCol = fmt.background().color();
                    if (bgCol.isValid() && bgCol.alpha() > 0) {
                        bgHex = bgCol.name(QColor::HexRgb).toUpper();
                    }
                }

                QString fgHex;
                if (!isCode && bgHex.isEmpty() && href.isEmpty()) {
                    QColor fgCol = fmt.foreground().color();
                    if (fgCol.isValid() && fgCol.alpha() > 0 && fgCol.rgb() != defaultRgb) {
                        fgHex = fgCol.name(QColor::HexRgb).toUpper();
                    }
                }

                if (!runs.isEmpty() &&
                    runs.last().bold == bold &&
                    runs.last().italic == italic &&
                    runs.last().strike == strike &&
                    runs.last().isCode == isCode &&
                    runs.last().anchorHref == href &&
                    runs.last().fgHex == fgHex &&
                    runs.last().bgHex == bgHex) {
                    runs.last().text += txt;
                } else {
                    runs.append(MdRun{txt, bold, italic, strike, isCode, href, fgHex, bgHex});
                }
            }

            // Group contiguous runs sharing the same (fgHex, bgHex) for clean outer <span>/<mark> tags
            QString lineMd;
            int idx = 0;
            while (idx < runs.size()) {
                const QString fgHex = runs[idx].fgHex;
                const QString bgHex = runs[idx].bgHex;
                QList<MdRun> group;
                while (idx < runs.size() && runs[idx].fgHex == fgHex && runs[idx].bgHex == bgHex) {
                    group.append(runs[idx]);
                    ++idx;
                }

                QString inner = formatStyledRuns(group, !bgHex.isEmpty());
                if (!bgHex.isEmpty()) {
                    QString contrastHex = contrastTextColor(QColor(bgHex)).name(QColor::HexRgb).toUpper();
                    lineMd += QStringLiteral("<mark style=\"background:%1;color:%2\">%3</mark>")
                                  .arg(bgHex, contrastHex, inner);
                } else if (!fgHex.isEmpty()) {
                    lineMd += QStringLiteral("<span style=\"color:%1\">%2</span>").arg(fgHex, inner);
                } else {
                    lineMd += inner;
                }
            }

            if (taskState == 1) {
                lines.append(QStringLiteral("- [ ] ") + lineMd);
            } else if (taskState == 2) {
                lines.append(QStringLiteral("- [x] ") + lineMd);
            } else if (isBullet) {
                lines.append(QStringLiteral("- ") + lineMd);
            } else if (isQuote) {
                lines.append(QStringLiteral("> ") + lineMd);
            } else if (tier == 3) {
                lines.append(QStringLiteral("# ") + lineMd);
            } else if (tier == 2) {
                lines.append(QStringLiteral("## ") + lineMd);
            } else if (tier == 1) {
                lines.append(QStringLiteral("### ") + lineMd);
            } else if (tier == -1) {
                lines.append(lineMd.isEmpty() ? QString() : (QStringLiteral("<small>") + lineMd + QStringLiteral("</small>")));
            } else {
                lines.append(lineMd);
            }

            block = block.next();
        }

        return lines.join(QLatin1Char('\n'));
    }

    void importMarkdown(const QString &markdown) {
        suppressCursorSync_ = true;
        document()->clear();

        QString normalized = markdown;
        normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
        QStringList lines = normalized.split(QLatin1Char('\n'));

        static const QRegularExpression kHrRe(QStringLiteral("^\\s*(?:(?:-\\s*){3,}|(?:\\*\\s*){3,}|(?:_\\s*){3,})\\s*$"));
        static const QRegularExpression kHeadingRe(QStringLiteral("^(#{1,6})\\s+(.*)$"));
        static const QRegularExpression kTaskRe(QStringLiteral("^\\s*[-*]\\s+\\[([ xX])\\]\\s*(.*)$"));
        static const QRegularExpression kBulletRe(QStringLiteral("^\\s*[-*]\\s+(.*)$"));
        static const QRegularExpression kQuoteRe(QStringLiteral("^>\\s?(.*)$"));

        QTextCursor cursor(document());
        cursor.beginEditBlock();

        for (int i = 0; i < lines.size(); ++i) {
            if (i > 0) {
                cursor.insertBlock();
            }
            QString line = lines[i];

            if (kHrRe.match(line).hasMatch()) {
                QTextBlockFormat bfmt;
                bfmt.setHeadingLevel(0);
                bfmt.setProperty(kSmallBlockProperty, false);
                bfmt.setProperty(kBlockquoteProperty, false);
                bfmt.setProperty(kBulletProperty, false);
                bfmt.setProperty(kTaskStateProperty, 0);
                bfmt.setLeftMargin(0);
                cursor.setBlockFormat(bfmt);

                QTextCharFormat divFmt;
                divFmt.setForeground(Qt::transparent);
                divFmt.setFont(makeFontWithFallback(
                    theme_.editorFontFamily,
                    theme_.editorFontSize,
                    theme_.editorFontWeight,
                    false));
                cursor.insertText(QStringLiteral("---"), divFmt);
                continue;
            }

            int tier = 0;
            bool isQuote = false;
            bool isBullet = false;
            int taskState = 0;

            QRegularExpressionMatch tm = kTaskRe.match(line);
            QRegularExpressionMatch bm = kBulletRe.match(line);
            QRegularExpressionMatch qm = kQuoteRe.match(line);
            QRegularExpressionMatch hm = kHeadingRe.match(line);

            if (tm.hasMatch()) {
                taskState = (tm.captured(1).compare(QLatin1String("x"), Qt::CaseInsensitive) == 0) ? 2 : 1;
                line = tm.captured(2);
            } else if (bm.hasMatch()) {
                isBullet = true;
                line = bm.captured(1);
            } else if (qm.hasMatch()) {
                isQuote = true;
                line = qm.captured(1);
            } else if (hm.hasMatch()) {
                int hashes = hm.captured(1).size();
                if (hashes == 1) tier = 3;
                else if (hashes == 2) tier = 2;
                else tier = 1;
                line = hm.captured(2);
            } else {
                QString trimmed = line.trimmed();
                if (trimmed.startsWith(QStringLiteral("<small>"), Qt::CaseInsensitive) &&
                    trimmed.endsWith(QStringLiteral("</small>"), Qt::CaseInsensitive)) {
                    auto [closeStart, closeEnd] = findClosingHtmlTag(trimmed, 7, QStringLiteral("small"));
                    if (closeEnd == trimmed.size() && closeStart >= 7) {
                        tier = -1;
                        line = trimmed.mid(7, closeStart - 7);
                    }
                }
            }

            QTextBlockFormat bfmt;
            bfmt.setHeadingLevel(tier == 3 ? 1 : (tier == 2 ? 2 : (tier == 1 ? 3 : 0)));
            bfmt.setProperty(kSmallBlockProperty, tier == -1);
            bfmt.setProperty(kBlockquoteProperty, isQuote);
            bfmt.setProperty(kBulletProperty, isBullet);
            bfmt.setProperty(kTaskStateProperty, taskState);
            bfmt.setLeftMargin(taskState > 0 ? 22 : (isBullet ? 18 : (isQuote ? 14 : 0)));
            cursor.setBlockFormat(bfmt);

            int px = pixelSizeForTier(tier);
            QTextCharFormat defaultBlockFmt;
            defaultBlockFmt.setForeground(theme_.textColors[0]);
            defaultBlockFmt.setBackground(Qt::NoBrush);
            defaultBlockFmt.setFont(makeFontWithFallback(
                theme_.editorFontFamily,
                px,
                theme_.editorFontWeight,
                false));
            cursor.setBlockCharFormat(defaultBlockFmt);

            InlineMdState baseState;
            baseState.pixelSize = px;
            parseMarkdownInline(cursor, line, baseState);
        }

        cursor.endEditBlock();

        QTextCursor startCursor(document());
        startCursor.movePosition(QTextCursor::Start);
        setTextCursor(startCursor);
        activeFontSize_ = pixelSizeForTier(blockSizeTier(startCursor.block()));
        formatExistingDividers();
        applyTypingFormatToCursor();
        suppressCursorSync_ = false;
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QTextEdit::resizeEvent(event);
        updateLineNumberAreaGeometry();
    }

    void showEvent(QShowEvent *event) override {
        QTextEdit::showEvent(event);
        updateLineNumberAreaGeometry();
    }

    void scrollContentsBy(int dx, int dy) override {
        QTextEdit::scrollContentsBy(dx, dy);
        if (showLineNumbers_ && lineNumberArea_) {
            lineNumberArea_->update();
        }
    }

    void focusOutEvent(QFocusEvent *event) override {
        if (pendingDeleteLineTimer_) {
            pendingDeleteLineTimer_->stop();
        }
        pendingDeleteLineKey_ = false;
        pendingDeleteLineFmtAction_ = -1;
        setLeaderMode(false);
        tabLeaderMode_ = false;
        lastLeaderTriggerMs_ = 0;
        lastNewTabTriggerMs_ = 0;
        lastDeleteLineTriggerMs_ = 0;
        lastSearchTriggerMs_ = 0;
        lastFindReplaceTriggerMs_ = 0;
        QTextEdit::focusOutEvent(event);
    }

    void paintEvent(QPaintEvent *event) override {
        QTextEdit::paintEvent(event);

        // Draw crisp full-width horizontal divider lines, blockquote accent bars, and task checkboxes
        QPainter p(viewport());
        p.setRenderHint(QPainter::Antialiasing, true);

        QTextBlock block = document()->begin();
        int vpHeight = viewport()->height();
        int vpWidth = viewport()->width();

        while (block.isValid()) {
            if (block.isVisible()) {
                QTextCursor bc(block);
                QRect r = cursorRect(bc);
                if (r.bottom() >= 0 && r.top() <= vpHeight) {
                    if (isDividerBlock(block)) {
                        p.setPen(QPen(theme_.dividerColor, 1.0));
                        int y = r.center().y();
                        p.drawLine(0, y, vpWidth, y);
                    } else {
                        QTextBlockFormat bfmt = block.blockFormat();
                        if (bfmt.boolProperty(kBlockquoteProperty)) {
                            QTextCursor endBc(block);
                            endBc.movePosition(QTextCursor::EndOfBlock);
                            QRect endR = cursorRect(endBc);
                            int topY = r.top() + 2;
                            int botY = std::max(r.bottom(), endR.bottom()) - 2;
                            QColor barCol = theme_.activeToolColor;
                            barCol.setAlpha(150);
                            p.setPen(Qt::NoPen);
                            p.setBrush(barCol);
                            p.drawRoundedRect(QRectF(2.0, topY, 2.5, std::max(8, botY - topY)), 1.25, 1.25);
                        }
                        if (bfmt.boolProperty(kBulletProperty)) {
                            QColor dotCol = theme_.activeTabColor;
                            dotCol.setAlpha(205);
                            p.setPen(Qt::NoPen);
                            p.setBrush(dotCol);
                            p.drawEllipse(QPointF(7.5, r.center().y()), 2.6, 2.6);
                        }
                        int taskState = bfmt.intProperty(kTaskStateProperty);
                        if (taskState == 1 || taskState == 2) {
                            qreal boxSize = 13.0;
                            qreal boxX = 2.0;
                            qreal boxY = r.center().y() - boxSize / 2.0;
                            QRectF boxR(boxX, boxY, boxSize, boxSize);
                            if (taskState == 2) {
                                p.setPen(Qt::NoPen);
                                p.setBrush(theme_.activeToolColor);
                                p.drawRoundedRect(boxR, 3.0, 3.0);
                                p.setPen(QPen(theme_.background, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                                p.setBrush(Qt::NoBrush);
                                QPainterPath check;
                                check.moveTo(boxX + 3.0, boxY + 6.7);
                                check.lineTo(boxX + 5.6, boxY + 9.4);
                                check.lineTo(boxX + 10.2, boxY + 3.8);
                                p.drawPath(check);
                            } else {
                                p.setPen(QPen(theme_.inactiveTabColor, 1.4));
                                p.setBrush(Qt::NoBrush);
                                p.drawRoundedRect(boxR, 3.0, 3.0);
                            }
                        }
                    }
                }
            }
            block = block.next();
        }
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            // 1. Toggle task checkbox when clicking in the left checkbox gutter
            QPoint pos = event->pos();
            if (pos.x() >= 0 && pos.x() <= 22) {
                QTextCursor c = cursorForPosition(QPoint(24, pos.y()));
                QTextBlock blk = c.block();
                int taskState = blk.isValid() ? blk.blockFormat().intProperty(kTaskStateProperty) : 0;
                if (taskState == 1 || taskState == 2) {
                    QTextCursor bc(blk);
                    QRect r = cursorRect(bc);
                    if (pos.y() >= r.top() - 4 && pos.y() <= r.bottom() + 4) {
                        QTextBlockFormat bfmt = blk.blockFormat();
                        bfmt.setProperty(kTaskStateProperty, (taskState == 2) ? 1 : 2);
                        bc.beginEditBlock();
                        bc.setBlockFormat(bfmt);
                        bc.endEditBlock();
                        viewport()->update();
                        if (onFormattingChanged) {
                            onFormattingChanged();
                        }
                        event->accept();
                        return;
                    }
                }
            }

            // 2. Ctrl+Click (or Cmd+Click on macOS) opens Markdown links
            if (event->modifiers() & Qt::ControlModifier) {
                QString href = anchorAt(pos);
                if (!href.isEmpty()) {
                    QDesktopServices::openUrl(QUrl::fromUserInput(href));
                    event->accept();
                    return;
                }
            }
        }
        QTextEdit::mousePressEvent(event);
    }

    static qint64 effectiveChordTimeout(qint64 configuredMs) {
#ifdef Q_OS_ANDROID
        return std::max<qint64>(configuredMs, 650);
#else
        return configuredMs;
#endif
    }

    static void resetPlatformInputMethod() {
        if (auto *im = QGuiApplication::inputMethod()) {
            im->reset();
        }
    }

    bool processChordKey(const QString &txt, int key, bool noModifiers) {
        // 1. Disambiguate jj + d (bullet list) vs jj + dd (delete current line)
        if (pendingDeleteLineKey_) {
            if (pendingDeleteLineTimer_) {
                pendingDeleteLineTimer_->stop();
            }
            pendingDeleteLineKey_ = false;
            int pendingFmt = pendingDeleteLineFmtAction_;
            pendingDeleteLineFmtAction_ = -1;
            setLeaderMode(false);

            const QString &dlTrig = keys_.deleteLineTrigger;
            QString secondChar = (dlTrig.size() == 2) ? dlTrig.mid(1, 1) : QStringLiteral("d");

            if (!txt.isEmpty() && txt.compare(secondChar, Qt::CaseInsensitive) == 0) {
                removeDividerBlock(textCursor().block());
                return true;
            }
            if (key == Qt::Key_Escape) {
                return true;
            }
            // Any other key immediately commits single-d (bullet list) and continues normally
            if (pendingFmt == 2) {
                toggleBulletList();
            }
        }

        // 1A. Handle optional separate tab_leader_trigger mode (disabled by default; tabs live under "jj")
        if (tabLeaderMode_) {
            tabLeaderMode_ = false;
            lastNewTabTriggerMs_ = 0;
            lastLeaderTriggerMs_ = 0;

            QString newKey = extractTabChordKey(keys_.newTabTrigger, keys_.newTab, keys_.newTabAlt, QStringLiteral("t"));
            QString prevKey = extractTabChordKey(keys_.newTabTrigger, keys_.prevTab, keys_.prevTabAlt, QStringLiteral("["));
            QString nextKey = extractTabChordKey(keys_.newTabTrigger, keys_.nextTab, keys_.nextTabAlt, QStringLiteral("]"));
            QString renKey = extractTabChordKey(keys_.newTabTrigger, keys_.renameTab, keys_.renameTabAlt, QStringLiteral("r"));

            if (!txt.isEmpty() && txt.compare(newKey, Qt::CaseInsensitive) == 0) {
                if (onNewTabTriggered) onNewTabTriggered();
                return true;
            }
            if (!txt.isEmpty() && txt.compare(prevKey, Qt::CaseInsensitive) == 0) {
                if (onPrevTabTriggered) onPrevTabTriggered();
                return true;
            }
            if (!txt.isEmpty() && txt.compare(nextKey, Qt::CaseInsensitive) == 0) {
                if (onNextTabTriggered) onNextTabTriggered();
                return true;
            }
            if (!txt.isEmpty() && txt.compare(renKey, Qt::CaseInsensitive) == 0) {
                if (onRenameTabTriggered) onRenameTabTriggered();
                return true;
            }
            if (key == Qt::Key_Escape) {
                return true;
            }
        }

        // 1B. Handle active leader mode (entered via quick leader_trigger chord, default "jj"):
        //     - j, k, l, ; -> Colors 1..4
        //     - a -> Bold, s -> Italic, d -> Bullet list, dd -> Delete line, f -> Checkbox list
        //     - h -> Reset, u -> Highlighter mode, n -> Line numbers
        //     - t -> New tab, r -> Rename tab, [ -> Prev tab, ] -> Next tab
        if (leaderMode_) {
            int colorIndex = -1;
            for (int i = 0; i < 4; ++i) {
                if (!txt.isEmpty() && txt.compare(keys_.colorKeys[i], Qt::CaseInsensitive) == 0) {
                    colorIndex = i;
                    break;
                }
            }

            int fmtAction = -1;
            for (int i = 0; i < 4; ++i) {
                if (!txt.isEmpty() && txt.compare(keys_.formatKeys[i], Qt::CaseInsensitive) == 0) {
                    fmtAction = i;
                    break;
                }
            }

            // Check if first key of delete_line_trigger (default "dd") was pressed after "jj"
            const QString &dlTrig = keys_.deleteLineTrigger;
            if (dlTrig.size() == 2 && !txt.isEmpty() &&
                txt.compare(dlTrig.left(1), Qt::CaseInsensitive) == 0) {
                lastLeaderTriggerMs_ = 0;
                lastNewTabTriggerMs_ = 0;
                pendingDeleteLineKey_ = true;
                pendingDeleteLineFmtAction_ = fmtAction;
                int waitMs = std::clamp<int>(static_cast<int>(effectiveChordTimeout(keys_.deleteLineTimeoutMs)), 120, 650);
                if (pendingDeleteLineTimer_) {
                    pendingDeleteLineTimer_->start(waitMs);
                }
                return true;
            }

            setLeaderMode(false);
            lastLeaderTriggerMs_ = 0;
            lastNewTabTriggerMs_ = 0;

            if (!txt.isEmpty() && txt.compare(keys_.highlightModeKey, Qt::CaseInsensitive) == 0) {
                toggleHighlightMode();
                return true;
            }
            if (!txt.isEmpty() && txt.compare(keys_.lineNumbersKey, Qt::CaseInsensitive) == 0) {
                toggleLineNumbers();
                return true;
            }
            if (!txt.isEmpty() && txt.compare(keys_.resetFormatKey, Qt::CaseInsensitive) == 0) {
                resetFormatting();
                return true;
            }
            if (!txt.isEmpty()) {
                QString newKey = extractTabChordKey(keys_.leaderTrigger, keys_.newTab, keys_.newTabAlt, QStringLiteral("t"));
                QString prevKey = extractTabChordKey(keys_.leaderTrigger, keys_.prevTab, keys_.prevTabAlt, QStringLiteral("["));
                QString nextKey = extractTabChordKey(keys_.leaderTrigger, keys_.nextTab, keys_.nextTabAlt, QStringLiteral("]"));
                QString renKey = extractTabChordKey(keys_.leaderTrigger, keys_.renameTab, keys_.renameTabAlt, QStringLiteral("r"));

                if (txt.compare(newKey, Qt::CaseInsensitive) == 0) {
                    if (onNewTabTriggered) onNewTabTriggered();
                    return true;
                }
                if (txt.compare(prevKey, Qt::CaseInsensitive) == 0) {
                    if (onPrevTabTriggered) onPrevTabTriggered();
                    return true;
                }
                if (txt.compare(nextKey, Qt::CaseInsensitive) == 0) {
                    if (onNextTabTriggered) onNextTabTriggered();
                    return true;
                }
                if (txt.compare(renKey, Qt::CaseInsensitive) == 0) {
                    if (onRenameTabTriggered) onRenameTabTriggered();
                    return true;
                }
            }
            if (colorIndex >= 0) {
                setActiveTypingColorSlot(colorIndex, true);
                return true;
            }
            if (fmtAction == 0) {
                toggleBold();
                return true;
            } else if (fmtAction == 1) {
                toggleItalic();
                return true;
            } else if (fmtAction == 2) {
                toggleBulletList();
                return true;
            } else if (fmtAction == 3) {
                toggleCheckboxList();
                return true;
            }

            if (key == Qt::Key_Escape) {
                return true;
            }
        }

        qint64 now = QDateTime::currentMSecsSinceEpoch();

        // 2A. Detect quick 2-character leader_trigger chord (default "jj", case-insensitive for mobile auto-cap "Jj")
        const QString &leadTrig = keys_.leaderTrigger;
        if (noModifiers && leadTrig.size() == 2 && !txt.isEmpty()) {
            QString firstChar = leadTrig.left(1);
            QString secondChar = leadTrig.mid(1, 1);

            if (txt.compare(secondChar, Qt::CaseInsensitive) == 0 &&
                lastLeaderTriggerMs_ > 0 &&
                (now - lastLeaderTriggerMs_) <= effectiveChordTimeout(keys_.leaderTimeoutMs)) {
                QTextCursor c = textCursor();
                int posInBlk = c.positionInBlock();
                if (!c.hasSelection() && posInBlk > 0 &&
                    c.block().text().mid(posInBlk - 1, 1).compare(firstChar, Qt::CaseInsensitive) == 0) {
                    c.deletePreviousChar();
                    setTextCursor(c);
                    lastLeaderTriggerMs_ = 0;
                    lastNewTabTriggerMs_ = 0;
                    setLeaderMode(true);
                    return true;
                }
            }
            lastLeaderTriggerMs_ = (txt.compare(firstChar, Qt::CaseInsensitive) == 0) ? now : 0;
        } else {
            lastLeaderTriggerMs_ = 0;
        }

        // 2B. Detect optional separate tab_leader_trigger chord (only when explicitly configured != leaderTrigger)
        const QString &ntTrig = keys_.newTabTrigger;
        if (noModifiers && ntTrig.size() == 2 &&
            ntTrig.compare(keys_.leaderTrigger, Qt::CaseInsensitive) != 0 &&
            !txt.isEmpty()) {
            QString firstChar = ntTrig.left(1);
            QString secondChar = ntTrig.mid(1, 1);

            if (txt.compare(secondChar, Qt::CaseInsensitive) == 0 &&
                lastNewTabTriggerMs_ > 0 &&
                (now - lastNewTabTriggerMs_) <= effectiveChordTimeout(keys_.newTabTimeoutMs)) {
                QTextCursor c = textCursor();
                int posInBlk = c.positionInBlock();
                if (!c.hasSelection() && posInBlk > 0 &&
                    c.block().text().mid(posInBlk - 1, 1).compare(firstChar, Qt::CaseInsensitive) == 0) {
                    c.deletePreviousChar();
                    setTextCursor(c);
                    lastNewTabTriggerMs_ = 0;
                    lastLeaderTriggerMs_ = 0;
                    setLeaderMode(false);
                    tabLeaderMode_ = true;
                    return true;
                }
            }
            lastNewTabTriggerMs_ = (txt.compare(firstChar, Qt::CaseInsensitive) == 0) ? now : 0;
        } else {
            lastNewTabTriggerMs_ = 0;
        }

        // 2C. Standalone "dd" is intentionally disabled so words like "additional"/"middle" type cleanly;
        //     delete-line is triggered via leader chord "jj" + "dd" (handled in section 1/1B above).
        lastDeleteLineTriggerMs_ = 0;

        // 2D. Detect quick 2-character search_trigger chord (default "\\") -> opens searchable notes overlay
        const QString &srchTrig = keys_.searchTrigger;
        if (noModifiers && srchTrig.size() == 2 && !txt.isEmpty()) {
            QString firstChar = srchTrig.left(1);
            QString secondChar = srchTrig.mid(1, 1);

            if (txt == secondChar &&
                lastSearchTriggerMs_ > 0 &&
                (now - lastSearchTriggerMs_) <= effectiveChordTimeout(keys_.searchTimeoutMs)) {
                QTextCursor c = textCursor();
                int posInBlk = c.positionInBlock();
                if (!c.hasSelection() && posInBlk > 0 &&
                    c.block().text().mid(posInBlk - 1, 1) == firstChar) {
                    c.deletePreviousChar();
                    setTextCursor(c);
                    lastSearchTriggerMs_ = 0;
                    lastFindReplaceTriggerMs_ = 0;
                    lastDeleteLineTriggerMs_ = 0;
                    lastLeaderTriggerMs_ = 0;
                    lastNewTabTriggerMs_ = 0;
                    setLeaderMode(false);
                    tabLeaderMode_ = false;
                    if (onSearchTriggered) {
                        onSearchTriggered();
                    }
                    return true;
                }
            }
            lastSearchTriggerMs_ = (txt == firstChar) ? now : 0;
        } else {
            lastSearchTriggerMs_ = 0;
        }

        // 2E. Detect quick 2-character find_replace_trigger chord (default "//") -> opens Vim-style find/replace bar
        const QString &frTrig = keys_.findReplaceTrigger;
        if (noModifiers && frTrig.size() == 2 && !txt.isEmpty()) {
            QString firstChar = frTrig.left(1);
            QString secondChar = frTrig.mid(1, 1);

            if (txt == secondChar &&
                lastFindReplaceTriggerMs_ > 0 &&
                (now - lastFindReplaceTriggerMs_) <= effectiveChordTimeout(keys_.findReplaceTimeoutMs)) {
                QTextCursor c = textCursor();
                int posInBlk = c.positionInBlock();
                if (!c.hasSelection() && posInBlk > 0 &&
                    c.block().text().mid(posInBlk - 1, 1) == firstChar) {
                    c.deletePreviousChar();
                    setTextCursor(c);
                    lastFindReplaceTriggerMs_ = 0;
                    lastSearchTriggerMs_ = 0;
                    lastDeleteLineTriggerMs_ = 0;
                    lastLeaderTriggerMs_ = 0;
                    lastNewTabTriggerMs_ = 0;
                    setLeaderMode(false);
                    tabLeaderMode_ = false;
                    if (onFindReplaceTriggered) {
                        onFindReplaceTriggered();
                    }
                    return true;
                }
            }
            lastFindReplaceTriggerMs_ = (txt == firstChar) ? now : 0;
        } else {
            lastFindReplaceTriggerMs_ = 0;
        }

        return false;
    }

    bool triggerTwoCharChord(const QString &twoChars) {
        if (twoChars.size() != 2) return false;
        if (keys_.leaderTrigger.size() == 2 &&
            twoChars.compare(keys_.leaderTrigger, Qt::CaseInsensitive) == 0) {
            lastLeaderTriggerMs_ = 0;
            lastNewTabTriggerMs_ = 0;
            setLeaderMode(true);
            return true;
        }
        if (keys_.newTabTrigger.size() == 2 &&
            keys_.newTabTrigger.compare(keys_.leaderTrigger, Qt::CaseInsensitive) != 0 &&
            twoChars.compare(keys_.newTabTrigger, Qt::CaseInsensitive) == 0) {
            lastNewTabTriggerMs_ = 0;
            lastLeaderTriggerMs_ = 0;
            setLeaderMode(false);
            tabLeaderMode_ = true;
            return true;
        }
        if (keys_.searchTrigger.size() == 2 && twoChars == keys_.searchTrigger) {
            lastSearchTriggerMs_ = 0;
            lastFindReplaceTriggerMs_ = 0;
            lastLeaderTriggerMs_ = 0;
            setLeaderMode(false);
            tabLeaderMode_ = false;
            if (onSearchTriggered) onSearchTriggered();
            return true;
        }
        if (keys_.findReplaceTrigger.size() == 2 && twoChars == keys_.findReplaceTrigger) {
            lastFindReplaceTriggerMs_ = 0;
            lastSearchTriggerMs_ = 0;
            lastLeaderTriggerMs_ = 0;
            setLeaderMode(false);
            tabLeaderMode_ = false;
            if (onFindReplaceTriggered) onFindReplaceTriggered();
            return true;
        }
        return false;
    }

    bool checkCommittedTailChords(const QString &committed) {
        if (committed.isEmpty()) return false;
        QTextCursor c = textCursor();
        if (c.hasSelection()) return false;
        int posInBlk = c.positionInBlock();
        if (posInBlk < 2) return false;
        QString tail = c.block().text().mid(posInBlk - 2, 2);
        if (triggerTwoCharChord(tail)) {
            c.deletePreviousChar();
            c.deletePreviousChar();
            setTextCursor(c);
            resetPlatformInputMethod();
            return true;
        }
        return false;
    }

    void keyPressEvent(QKeyEvent *event) override {
        int key = event->key();
        if (key == Qt::Key_Shift || key == Qt::Key_Control ||
            key == Qt::Key_Alt || key == Qt::Key_Meta) {
            QTextEdit::keyPressEvent(event);
            return;
        }

        bool noModifiers = !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
        if (processChordKey(event->text(), key, noModifiers)) {
            event->accept();
#ifdef Q_OS_ANDROID
            forceFullUpdate();
#endif
            return;
        }

        QTextCursor cursor = textCursor();

        // 3. Single-keystroke removal of a divider block on Backspace/Delete
        if (!cursor.hasSelection()) {
            if (event->key() == Qt::Key_Backspace) {
                if (isDividerBlock(cursor.block())) {
                    removeDividerBlock(cursor.block());
                    event->accept();
                    return;
                }
                if (cursor.atBlockStart() &&
                    (blockSizeTier(cursor.block()) != 0 ||
                     cursor.block().blockFormat().boolProperty(kBlockquoteProperty) ||
                     cursor.block().blockFormat().boolProperty(kBulletProperty) ||
                     cursor.block().blockFormat().intProperty(kTaskStateProperty) > 0)) {
                    suppressCursorSync_ = true;
                    QTextCursor editCursor(cursor.block());
                    editCursor.beginEditBlock();
                    QTextBlockFormat bfmt = cursor.block().blockFormat();
                    bfmt.setProperty(kBlockquoteProperty, false);
                    bfmt.setProperty(kBulletProperty, false);
                    bfmt.setProperty(kTaskStateProperty, 0);
                    bfmt.setLeftMargin(0);
                    editCursor.setBlockFormat(bfmt);
                    applyTierToBlock(cursor.block(), 0);
                    editCursor.endEditBlock();
                    activeFontSize_ = pixelSizeForTier(0);
                    applyTypingFormatToCursor();
                    suppressCursorSync_ = false;
                    viewport()->update();
                    if (onToolbarSyncNeeded) {
                        onToolbarSyncNeeded();
                    }
                    if (onFormattingChanged) {
                        onFormattingChanged();
                    }
                    event->accept();
                    return;
                }
                if (cursor.atBlockStart() && cursor.block().previous().isValid() &&
                    isDividerBlock(cursor.block().previous())) {
                    removeDividerBlock(cursor.block().previous());
                    event->accept();
                    return;
                }
            } else if (event->key() == Qt::Key_Delete) {
                if (isDividerBlock(cursor.block())) {
                    removeDividerBlock(cursor.block());
                    event->accept();
                    return;
                }
                if (cursor.atBlockEnd() && cursor.block().next().isValid() &&
                    isDividerBlock(cursor.block().next())) {
                    removeDividerBlock(cursor.block().next());
                    event->accept();
                    return;
                }
            }
        }

        // 4. Prevent typing inside an existing divider block; step onto a new line first
        if (!cursor.hasSelection() && isDividerBlock(cursor.block())) {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
                cursor.beginEditBlock();
                if (cursor.atBlockStart()) {
                    cursor.insertBlock();
                    cursor.movePosition(QTextCursor::PreviousBlock);
                } else {
                    cursor.movePosition(QTextCursor::EndOfBlock);
                    cursor.insertBlock();
                }
                QTextCharFormat fmt = currentTypingCharFormat();
                cursor.setCharFormat(fmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
                applyTypingFormatToCursor();
                event->accept();
                return;
            }
            if (!event->text().isEmpty() && noModifiers) {
                cursor.beginEditBlock();
                cursor.movePosition(QTextCursor::EndOfBlock);
                cursor.insertBlock();
                QTextCharFormat fmt = currentTypingCharFormat();
                cursor.setCharFormat(fmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
            }
        }

        // 4B. Smart Enter on headings, blockquotes, bullet lists, and task checkboxes
        if (!cursor.hasSelection() &&
            !isDividerBlock(cursor.block()) &&
            (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
            noModifiers) {
            QTextBlockFormat curBfmt = cursor.block().blockFormat();
            bool isQuote = curBfmt.boolProperty(kBlockquoteProperty);
            bool isBullet = curBfmt.boolProperty(kBulletProperty);
            int taskState = curBfmt.intProperty(kTaskStateProperty);
            bool blockEmpty = cursor.block().text().trimmed().isEmpty();

            if ((isQuote || isBullet || taskState > 0) && blockEmpty) {
                // Pressing Enter on an empty task/bullet/blockquote exits back to a normal paragraph
                suppressCursorSync_ = true;
                cursor.beginEditBlock();
                curBfmt.setProperty(kBlockquoteProperty, false);
                curBfmt.setProperty(kBulletProperty, false);
                curBfmt.setProperty(kTaskStateProperty, 0);
                curBfmt.setLeftMargin(0);
                cursor.setBlockFormat(curBfmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
                applyTypingFormatToCursor();
                suppressCursorSync_ = false;
                viewport()->update();
                if (onToolbarSyncNeeded) {
                    onToolbarSyncNeeded();
                }
                if (onFormattingChanged) {
                    onFormattingChanged();
                }
                event->accept();
                return;
            }
            if ((taskState > 0 || isBullet) && cursor.atBlockEnd()) {
                // Pressing Enter at end of a non-empty task or bullet creates the next item
                suppressCursorSync_ = true;
                cursor.beginEditBlock();
                QTextBlockFormat nextBfmt;
                nextBfmt.setHeadingLevel(0);
                nextBfmt.setProperty(kSmallBlockProperty, false);
                nextBfmt.setProperty(kBlockquoteProperty, false);
                nextBfmt.setProperty(kBulletProperty, isBullet && taskState <= 0);
                nextBfmt.setProperty(kTaskStateProperty, taskState > 0 ? 1 : 0);
                nextBfmt.setLeftMargin(taskState > 0 ? 22 : 18);
                QTextCharFormat nextCfmt = currentTypingCharFormat();
                cursor.insertBlock(nextBfmt, nextCfmt);
                cursor.setCharFormat(nextCfmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
                applyTypingFormatToCursor();
                suppressCursorSync_ = false;
                viewport()->update();
                event->accept();
                return;
            }
            if (cursor.atBlockEnd() && blockSizeTier(cursor.block()) != 0) {
                suppressCursorSync_ = true;
                cursor.beginEditBlock();
                QTextBlockFormat normalBfmt;
                normalBfmt.setHeadingLevel(0);
                normalBfmt.setProperty(kSmallBlockProperty, false);
                normalBfmt.setProperty(kBlockquoteProperty, false);
                normalBfmt.setProperty(kBulletProperty, false);
                normalBfmt.setProperty(kTaskStateProperty, 0);
                normalBfmt.setLeftMargin(0);
                activeFontSize_ = pixelSizeForTier(0);
                QTextCharFormat normalCfmt = currentTypingCharFormat();
                cursor.insertBlock(normalBfmt, normalCfmt);
                cursor.setCharFormat(normalCfmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
                applyTypingFormatToCursor();
                suppressCursorSync_ = false;
                if (onToolbarSyncNeeded) {
                    onToolbarSyncNeeded();
                }
                event->accept();
                return;
            }
        }

        // 5. Ensure typed characters always use the currently selected typing color/bold/italic/size
        if (!event->text().isEmpty() && noModifiers) {
            applyTypingFormatToCursor();
        }

        QTextEdit::keyPressEvent(event);

        // 6. Live Markdown conversion (#, ##, ###, >, - [ ], ---, **bold**, *italic*, ~~strike~~, `code`, ==hl==, [link](url))
        if (!event->text().isEmpty() && noModifiers) {
            tryConvertLiveMarkdown(event->text());
        }
#ifdef Q_OS_ANDROID
        forceFullUpdate();
#endif
    }

    void inputMethodEvent(QInputMethodEvent *event) override {
        if (event) {
            const QString commit = event->commitString();
            const QString preedit = event->preeditString();
            const int repLen = event->replacementLength();

            // 1. Single-character IME commit (most common Android soft keyboard path with ImhNoPredictiveText)
            if (commit.size() == 1 && repLen == 0 && preedit.isEmpty()) {
                if (processChordKey(commit, Qt::Key_unknown, true)) {
                    resetPlatformInputMethod();
                    event->accept();
                    forceFullUpdate();
                    return;
                }
            }

            // 2. Active leader/pending chord receiving a single-char composing preedit or replacement commit
            if (leaderMode_ || pendingDeleteLineKey_ || tabLeaderMode_) {
                QString candidate;
                if (commit.isEmpty() && preedit.size() == 1) {
                    candidate = preedit;
                } else if (!commit.isEmpty() && preedit.isEmpty()) {
                    candidate = commit.right(1);
                }
                if (!candidate.isEmpty() && processChordKey(candidate, Qt::Key_unknown, true)) {
                    QInputMethodEvent clearPreedit;
                    QTextEdit::inputMethodEvent(&clearPreedit);
                    resetPlatformInputMethod();
                    event->accept();
                    forceFullUpdate();
                    return;
                }
            }

            // 3. Composing preedit ending in a 2-char chord (e.g. Gboard buffering "jj", "Jj", "//", "\\")
            if (commit.isEmpty() && preedit.size() >= 2) {
                QString tail = preedit.right(2);
                if (triggerTwoCharChord(tail)) {
                    QString prefix = preedit.left(preedit.size() - 2);
                    QInputMethodEvent flushEv;
                    if (!prefix.isEmpty()) {
                        flushEv.setCommitString(prefix);
                    }
                    QTextEdit::inputMethodEvent(&flushEv);
                    resetPlatformInputMethod();
                    event->accept();
                    forceFullUpdate();
                    return;
                }
            }

            QTextCursor cursor = textCursor();
            if (!cursor.hasSelection() && isDividerBlock(cursor.block()) &&
                (!commit.isEmpty() || !preedit.isEmpty())) {
                cursor.beginEditBlock();
                cursor.movePosition(QTextCursor::EndOfBlock);
                cursor.insertBlock();
                QTextCharFormat fmt = currentTypingCharFormat();
                cursor.setCharFormat(fmt);
                cursor.endEditBlock();
                setTextCursor(cursor);
            }
            applyTypingFormatToCursor();
        }

        QTextEdit::inputMethodEvent(event);

        if (event && !event->commitString().isEmpty()) {
            const QString commit = event->commitString();
            // 4. Multi-char / replacement commits (e.g. Gboard replacing "j" with "jj" or committing "jj" at once)
            if (commit.size() >= 2 || event->replacementLength() > 0) {
                if (checkCommittedTailChords(commit)) {
                    forceFullUpdate();
                    return;
                }
            }
            tryConvertLiveMarkdown(commit);
        }
        forceFullUpdate();
    }

    void insertFromMimeData(const QMimeData *source) override {
        if (!source || !source->hasText()) {
            return;
        }
        QTextCursor cursor = textCursor();
        cursor.insertText(source->text(), currentTypingCharFormat());
        setTextCursor(cursor);
        formatExistingDividers();
    }

private:
    class LineNumberArea : public QWidget {
    public:
        explicit LineNumberArea(NoteEditor *editor)
            : QWidget(editor), editor_(editor) {
            setCursor(Qt::ArrowCursor);
        }

        QSize sizeHint() const override {
            return QSize(editor_->lineNumberAreaWidth(), 0);
        }

    protected:
        void paintEvent(QPaintEvent *event) override {
            editor_->paintLineNumberArea(event);
        }

        void mousePressEvent(QMouseEvent *event) override {
            if (event->button() == Qt::LeftButton) {
                editor_->handleLineNumberClick(event->pos().y());
                event->accept();
                return;
            }
            QWidget::mousePressEvent(event);
        }

        void wheelEvent(QWheelEvent *event) override {
            QCoreApplication::sendEvent(editor_->viewport(), event);
        }

    private:
        NoteEditor *editor_;
    };

    QFont lineNumberFont() const {
        int numPx = std::clamp(theme_.editorFontSize - 2, 10, 24);
        return makeFontWithFallback(
            theme_.editorFontFamily,
            numPx,
            QFont::Normal);
    }

    int lineNumberAreaWidth() const {
        if (!showLineNumbers_) {
            return 0;
        }
        int maxBlock = std::max(1, document()->blockCount());
        int digits = 2;
        while (maxBlock >= 100) {
            maxBlock /= 10;
            ++digits;
        }
        QFontMetrics fm(lineNumberFont());
        int digitW = fm.horizontalAdvance(QLatin1Char('9'));
        constexpr int kRightGap = 12;
        return digitW * digits + kRightGap;
    }

    void updateLineNumberAreaWidth() {
        int leftMargin = lineNumberAreaWidth();
        if (viewportMargins().left() != leftMargin) {
            setViewportMargins(leftMargin, 0, 0, 0);
        }
        updateLineNumberAreaGeometry();
    }

    void updateLineNumberAreaGeometry() {
        if (!lineNumberArea_) {
            return;
        }
        if (!showLineNumbers_) {
            lineNumberArea_->hide();
            return;
        }
        QRect cr = contentsRect();
        QRect vp = viewport()->geometry();
        lineNumberArea_->setGeometry(cr.left(), vp.top(), lineNumberAreaWidth(), vp.height());
        lineNumberArea_->show();
        lineNumberArea_->update();
    }

    void handleLineNumberClick(int y) {
        setFocus();
        QTextCursor c = cursorForPosition(QPoint(0, y));
        c.movePosition(QTextCursor::StartOfBlock);
        setTextCursor(c);
    }

    void paintLineNumberArea(QPaintEvent *event) {
        if (!showLineNumbers_ || !lineNumberArea_) {
            return;
        }
        QPainter p(lineNumberArea_);
        p.fillRect(event->rect(), theme_.background);

        QFont numFont = lineNumberFont();
        p.setFont(numFont);
        QFontMetrics fm(numFont);

        QColor inactiveCol = theme_.inactiveTabColor;
        inactiveCol.setAlpha(std::min(inactiveCol.alpha(), 110));
        QColor activeCol = theme_.activeTabColor;

        int areaHeight = lineNumberArea_->height();
        constexpr int kRightGap = 12;
        int numRight = std::max(0, lineNumberArea_->width() - kRightGap);
        int currentBlockNum = textCursor().blockNumber();

        QTextBlock block = cursorForPosition(QPoint(0, 0)).block();
        if (block.previous().isValid()) {
            block = block.previous();
        }
        if (!block.isValid()) {
            block = document()->begin();
        }

        while (block.isValid()) {
            if (block.isVisible()) {
                QTextCursor bc(block);
                QRect r = cursorRect(bc);
                if (r.top() > areaHeight + fm.height()) {
                    break;
                }
                if (r.bottom() >= -fm.height()) {
                    int blkNum = block.blockNumber();
                    p.setPen(blkNum == currentBlockNum ? activeCol : inactiveCol);
                    int textH = std::max(r.height(), fm.height());
                    int textY = r.center().y() - textH / 2;
                    p.drawText(QRect(0, textY, numRight, textH),
                               Qt::AlignRight | Qt::AlignVCenter,
                               QString::number(blkNum + 1));
                }
            }
            block = block.next();
        }
    }

    QString extractTabChordKey(const QString &leader, const QString &primary, const QString &alt, const QString &fallback) const {
        if (!leader.isEmpty()) {
            QString prefix = leader + QLatin1String("+");
            if (primary.startsWith(prefix, Qt::CaseInsensitive) && primary.size() > prefix.size()) {
                return primary.mid(prefix.size()).trimmed();
            }
            if (alt.startsWith(prefix, Qt::CaseInsensitive) && alt.size() > prefix.size()) {
                return alt.mid(prefix.size()).trimmed();
            }
        }
        return fallback;
    }

    static int matchColorSlot(const QColor &c, const std::array<QColor, 4> &palette) {
        if (!c.isValid()) return -1;
        for (int i = 0; i < 4; ++i) {
            if (c.rgb() == palette[i].rgb()) {
                return i;
            }
        }
        return -1;
    }

    void applySpanFontOverride(QTextCursor selectionCursor,
                               const std::function<void(bool &italic, bool &bold, int &px)> &mutator) {
        int selStart = selectionCursor.selectionStart();
        int selEnd = selectionCursor.selectionEnd();
        if (selEnd <= selStart) return;

        struct SpanMod {
            int start;
            int end;
            QColor color;
            QBrush bgBrush;
            bool italic;
            bool bold;
            int px;
        };
        QList<SpanMod> mods;

        QTextBlock block = document()->findBlock(selStart);
        while (block.isValid() && block.position() < selEnd) {
            if (!isDividerBlock(block)) {
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    QTextFragment frag = it.fragment();
                    if (!frag.isValid()) continue;
                    int fStart = frag.position();
                    int fEnd = fStart + frag.length();
                    int oStart = std::max(selStart, fStart);
                    int oEnd = std::min(selEnd, fEnd);
                    if (oEnd > oStart) {
                        QTextCharFormat cfmt = frag.charFormat();
                        QColor col = cfmt.foreground().color();
                        if (!col.isValid() || col.alpha() == 0) col = activeColor_;
                        QBrush bg = cfmt.background();
                        QFont f = cfmt.font();
                        bool itl = f.italic();
                        bool b = f.weight() >= QFont::Bold;
                        int px = f.pixelSize() > 0 ? f.pixelSize() : activeFontSize_;
                        mutator(itl, b, px);
                        mods.append(SpanMod{oStart, oEnd, col, bg, itl, b, px});
                    }
                }
            }
            block = block.next();
        }

        QTextCursor editCursor(document());
        editCursor.beginEditBlock();
        for (const SpanMod &m : mods) {
            editCursor.setPosition(m.start);
            editCursor.setPosition(m.end, QTextCursor::KeepAnchor);
            QTextCharFormat fmt;
            fmt.setForeground(m.color);
            fmt.setBackground(m.bgBrush);
            fmt.setFont(makeFontWithFallback(
                theme_.editorFontFamily,
                m.px,
                m.bold ? QFont::Bold : theme_.editorFontWeight,
                m.italic));
            editCursor.mergeCharFormat(fmt);
        }
        editCursor.endEditBlock();
        formatExistingDividers();
    }

    struct InlineMdState {
        bool bold = false;
        bool italic = false;
        bool strike = false;
        bool isCode = false;
        QString anchorHref;
        QColor fgColor;
        QColor bgColor;
        int pixelSize = 16;
    };

    void tryConvertLiveMarkdown(const QString &insertedText) {
        if (insertedText.isEmpty()) {
            return;
        }
        QTextCursor after = textCursor();
        QTextBlock blk = after.block();
        if (after.hasSelection() || !blk.isValid()) {
            return;
        }

        int posInBlk = after.positionInBlock();
        QString prefix = blk.text().left(posInBlk);

        // 1. Divider trigger (default "---") must run before the isDividerBlock(blk) guard,
        //    since typing "---" on an empty line immediately matches isDividerBlock(blk).
        const QString &divTrig = keys_.dividerTrigger;
        if (!divTrig.isEmpty() && prefix.endsWith(divTrig)) {
            convertTypedTriggerToDivider(after, divTrig.size());
            return;
        }

        if (isDividerBlock(blk)) {
            return;
        }

        // 2. Block-level triggers on space: "# ", "## ", "### ", "> ", "- ", "* ", "- [ ] ", "[ ] ", "- [x] ", "[] "
        if (insertedText.endsWith(QLatin1Char(' '))) {
            int targetTier = 0;
            bool makeQuote = false;
            bool makeBullet = false;
            int makeTask = 0;

            if (prefix == QLatin1String("# ")) targetTier = 3;
            else if (prefix == QLatin1String("## ")) targetTier = 2;
            else if (prefix == QLatin1String("### ")) targetTier = 1;
            else if (prefix == QLatin1String("> ")) makeQuote = true;
            else if (prefix == QLatin1String("- ") || prefix == QLatin1String("* ")) makeBullet = true;
            else if (prefix == QLatin1String("- [ ] ") || prefix == QLatin1String("* [ ] ") ||
                     prefix == QLatin1String("[ ] ") || prefix == QLatin1String("[] ")) makeTask = 1;
            else if (prefix == QLatin1String("- [x] ") || prefix == QLatin1String("- [X] ") ||
                     prefix == QLatin1String("* [x] ") || prefix == QLatin1String("* [X] ") ||
                     prefix == QLatin1String("[x] ") || prefix == QLatin1String("[X] ")) makeTask = 2;

            if (targetTier > 0 || makeQuote || makeBullet || makeTask > 0) {
                suppressCursorSync_ = true;
                after.beginEditBlock();
                after.movePosition(QTextCursor::StartOfBlock);
                after.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, prefix.size());
                after.removeSelectedText();
                if (targetTier > 0) {
                    applyTierToBlock(after.block(), targetTier);
                    activeFontSize_ = pixelSizeForTier(targetTier);
                } else {
                    QTextBlockFormat bfmt = after.block().blockFormat();
                    bfmt.setProperty(kBlockquoteProperty, makeQuote);
                    bfmt.setProperty(kBulletProperty, makeBullet);
                    bfmt.setProperty(kTaskStateProperty, makeTask);
                    bfmt.setLeftMargin(makeTask > 0 ? 22 : (makeBullet ? 18 : 14));
                    after.setBlockFormat(bfmt);
                }
                after.endEditBlock();
                setTextCursor(after);
                applyTypingFormatToCursor();
                suppressCursorSync_ = false;
                viewport()->update();
                if (onToolbarSyncNeeded) {
                    onToolbarSyncNeeded();
                }
                if (onFormattingChanged) {
                    onFormattingChanged();
                }
                return;
            }
        }

        // 3. Inline Markdown triggers on closing delimiter: *, ~, `, =, )
        QChar lastCh = insertedText.back();
        if (lastCh != QLatin1Char('*') && lastCh != QLatin1Char('~') &&
            lastCh != QLatin1Char('`') && lastCh != QLatin1Char('=') &&
            lastCh != QLatin1Char(')')) {
            return;
        }

        auto replaceSpanWithState = [&](int matchStartInBlk, int matchLen, const QString &innerText, const InlineMdState &st) {
            suppressCursorSync_ = true;
            QTextCursor c(document());
            c.beginEditBlock();
            c.setPosition(blk.position() + matchStartInBlk);
            c.setPosition(blk.position() + matchStartInBlk + matchLen, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            emitMarkdownChunk(c, innerText, st);
            c.endEditBlock();
            setTextCursor(c);
            applyTypingFormatToCursor();
            suppressCursorSync_ = false;
            viewport()->update();
            if (onFormattingChanged) {
                onFormattingChanged();
            }
        };

        int curPx = pixelSizeForTier(blockSizeTier(blk));

        // 3A. Inline code: `code`
        if (lastCh == QLatin1Char('`')) {
            static const QRegularExpression kLiveCodeRe(QStringLiteral("`([^`\\n]+)`$"));
            QRegularExpressionMatch m = kLiveCodeRe.match(prefix);
            if (m.hasMatch()) {
                InlineMdState st;
                st.isCode = true;
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), m.captured(1), st);
                return;
            }
        }

        // 3B. Strikethrough: ~~text~~
        if (lastCh == QLatin1Char('~')) {
            static const QRegularExpression kLiveStrikeRe(QStringLiteral("~~([^~\\s][^~]*?[^~\\s]|[^~\\s])~~$"));
            QRegularExpressionMatch m = kLiveStrikeRe.match(prefix);
            if (m.hasMatch()) {
                InlineMdState st;
                st.strike = true;
                st.fgColor = activeColor_;
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), m.captured(1), st);
                return;
            }
        }

        // 3C. Highlight: ==text==
        if (lastCh == QLatin1Char('=')) {
            static const QRegularExpression kLiveHlRe(QStringLiteral("==([^=\\s][^=]*?[^=\\s]|[^=\\s])==$"));
            QRegularExpressionMatch m = kLiveHlRe.match(prefix);
            if (m.hasMatch()) {
                InlineMdState st;
                st.bgColor = theme_.textColors[2];
                st.fgColor = contrastTextColor(st.bgColor);
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), m.captured(1), st);
                return;
            }
        }

        // 3D. Link: [label](url)
        if (lastCh == QLatin1Char(')')) {
            static const QRegularExpression kLiveLinkRe(QStringLiteral("\\[([^\\]\\n]+)\\]\\(([^\\s)\\n]+)\\)$"));
            QRegularExpressionMatch m = kLiveLinkRe.match(prefix);
            if (m.hasMatch()) {
                InlineMdState st;
                st.anchorHref = m.captured(2);
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), m.captured(1), st);
                return;
            }
        }

        // 3E. Bold/Italic: ***text***, **text**, *text*
        if (lastCh == QLatin1Char('*')) {
            static const QRegularExpression kLiveBoldItalicRe(QStringLiteral("\\*\\*\\*([^*\\s][^*]*?[^*\\s]|[^*\\s])\\*\\*\\*$"));
            QRegularExpressionMatch mbi = kLiveBoldItalicRe.match(prefix);
            if (mbi.hasMatch()) {
                InlineMdState st;
                st.bold = true;
                st.italic = true;
                st.fgColor = activeColor_;
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(mbi.capturedStart()), static_cast<int>(mbi.capturedLength()), mbi.captured(1), st);
                return;
            }
            static const QRegularExpression kLiveBoldRe(QStringLiteral("(?<!\\*)\\*\\*([^*\\s][^*]*?[^*\\s]|[^*\\s])\\*\\*$"));
            QRegularExpressionMatch mb = kLiveBoldRe.match(prefix);
            if (mb.hasMatch()) {
                InlineMdState st;
                st.bold = true;
                st.fgColor = activeColor_;
                st.pixelSize = curPx;
                replaceSpanWithState(static_cast<int>(mb.capturedStart()), static_cast<int>(mb.capturedLength()), mb.captured(1), st);
                return;
            }
            // Single *italic* (only when not ending in ** so typing **bold** doesn't trigger prematurely)
            if (prefix.size() >= 3 && !prefix.endsWith(QLatin1String("**"))) {
                static const QRegularExpression kLiveItalicRe(QStringLiteral("(?<!\\*)\\*([^*\\s][^*]*?[^*\\s]|[^*\\s])\\*$"));
                QRegularExpressionMatch mi = kLiveItalicRe.match(prefix);
                if (mi.hasMatch()) {
                    InlineMdState st;
                    st.italic = true;
                    st.fgColor = activeColor_;
                    st.pixelSize = curPx;
                    replaceSpanWithState(static_cast<int>(mi.capturedStart()), static_cast<int>(mi.capturedLength()), mi.captured(1), st);
                    return;
                }
            }
        }
    }

    void applyTierToBlock(const QTextBlock &block, int tier) {
        if (!block.isValid() || isDividerBlock(block)) {
            return;
        }
        int clamped = std::clamp(tier, -1, 3);
        int px = pixelSizeForTier(clamped);

        QTextCursor c(block);
        QTextBlockFormat bfmt = block.blockFormat();
        bfmt.setHeadingLevel(clamped == 3 ? 1 : (clamped == 2 ? 2 : (clamped == 1 ? 3 : 0)));
        bfmt.setProperty(kSmallBlockProperty, clamped == -1);
        c.setBlockFormat(bfmt);

        QTextCharFormat bcf = block.charFormat();
        QFont bf = bcf.font();
        bcf.setFont(makeFontWithFallback(
            theme_.editorFontFamily,
            px,
            bf.weight() >= QFont::Bold ? QFont::Bold : theme_.editorFontWeight,
            bf.italic()));
        c.setBlockCharFormat(bcf);

        for (auto it = block.begin(); !it.atEnd(); ++it) {
            QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            QTextCharFormat curFmt = frag.charFormat();
            QFont f = curFmt.font();
            QTextCharFormat upd;
            upd.setFont(makeFontWithFallback(
                theme_.editorFontFamily,
                px,
                f.weight() >= QFont::Bold ? QFont::Bold : theme_.editorFontWeight,
                f.italic()));
            c.setPosition(frag.position());
            c.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
            c.mergeCharFormat(upd);
        }
    }

    static QString decodeHtmlEntities(const QString &s) {
        QString out = s;
        out.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
        out.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
        out.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
        return out;
    }

    static QColor parseCssColorProp(const QString &styleAttr, const QStringList &propNames) {
        for (const QString &prop : propNames) {
            QRegularExpression re(
                QStringLiteral("(?:^|;)\\s*%1\\s*:\\s*([^;\"']+)").arg(QRegularExpression::escape(prop)),
                QRegularExpression::CaseInsensitiveOption);
            QRegularExpressionMatch m = re.match(styleAttr);
            if (m.hasMatch()) {
                QColor c(m.captured(1).trimmed());
                if (c.isValid()) {
                    return c;
                }
            }
        }
        return {};
    }

    static std::pair<int, int> findClosingHtmlTag(const QString &text, int searchFrom, const QString &tagName) {
        QRegularExpression tokenRe(
            QStringLiteral("<(/?)%1(?:\\s+[^>]*)?>").arg(QRegularExpression::escape(tagName)),
            QRegularExpression::CaseInsensitiveOption);
        int depth = 1;
        int pos = searchFrom;
        while (pos < text.size()) {
            QRegularExpressionMatch m = tokenRe.match(text, pos);
            if (!m.hasMatch()) {
                return {-1, -1};
            }
            bool isClose = !m.captured(1).isEmpty();
            if (isClose) {
                --depth;
                if (depth == 0) {
                    return {static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedEnd())};
                }
            } else {
                ++depth;
            }
            pos = static_cast<int>(m.capturedEnd());
        }
        return {-1, -1};
    }

    void emitMarkdownChunk(QTextCursor &cursor, const QString &raw, const InlineMdState &state) const {
        if (raw.isEmpty()) {
            return;
        }
        QTextCharFormat fmt;
        if (state.isCode) {
            fmt.setProperty(kInlineCodeProperty, true);
            fmt.setBackground(inlineCodeBackground());
            fmt.setForeground(state.fgColor.isValid() ? state.fgColor : theme_.textColors[0]);
            fmt.setFont(makeMonospaceFontWithFallback(std::max(11, state.pixelSize - 1)));
            cursor.insertText(raw, fmt);
            return;
        }
        if (state.bgColor.isValid()) {
            fmt.setBackground(state.bgColor);
            fmt.setForeground(state.fgColor.isValid() ? state.fgColor : contrastTextColor(state.bgColor));
        } else if (!state.anchorHref.isEmpty()) {
            fmt.setBackground(Qt::NoBrush);
            fmt.setForeground(state.fgColor.isValid() ? state.fgColor : theme_.activeToolColor);
            fmt.setAnchor(true);
            fmt.setAnchorHref(state.anchorHref);
            fmt.setFontUnderline(true);
        } else {
            fmt.setBackground(Qt::NoBrush);
            fmt.setForeground(state.fgColor.isValid() ? state.fgColor : theme_.textColors[0]);
        }
        QFont font = makeFontWithFallback(
            theme_.editorFontFamily,
            state.pixelSize,
            state.bold ? QFont::Bold : theme_.editorFontWeight,
            state.italic);
        font.setStrikeOut(state.strike);
        fmt.setFont(font);
        fmt.setFontStrikeOut(state.strike);
        cursor.insertText(decodeHtmlEntities(raw), fmt);
    }

    void parseMarkdownInline(QTextCursor &cursor, const QString &text, const InlineMdState &state) const {
        static const QRegularExpression kOpenTagRe(
            QStringLiteral("^<(span|mark|small|b|strong|i|em)(?:\\s+([^>]*))?>"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kStyleAttrRe(
            QStringLiteral("style\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"),
            QRegularExpression::CaseInsensitiveOption);

        auto isWordChar = [](QChar ch) {
            return ch.isLetterOrNumber() || ch == QLatin1Char('_');
        };

        QString plainBuf;
        auto flushPlain = [&]() {
            if (!plainBuf.isEmpty()) {
                emitMarkdownChunk(cursor, plainBuf, state);
                plainBuf.clear();
            }
        };

        const int len = text.size();
        int i = 0;
        while (i < len) {
            // 1. Backslash escapes (\*, \_, \\)
            if (text[i] == QLatin1Char('\\') && i + 1 < len &&
                (text[i + 1] == QLatin1Char('*') || text[i + 1] == QLatin1Char('_') || text[i + 1] == QLatin1Char('\\'))) {
                plainBuf.append(text[i + 1]);
                i += 2;
                continue;
            }

            // 2. Inline HTML tags: <span>, <mark>, <small>, <b>, <strong>, <i>, <em>
            if (text[i] == QLatin1Char('<')) {
                QRegularExpressionMatch tm = kOpenTagRe.match(text.mid(i));
                if (tm.hasMatch()) {
                    QString tag = tm.captured(1).toLower();
                    QString attrs = tm.captured(2);
                    int afterOpen = i + static_cast<int>(tm.capturedLength());
                    auto [closeStart, closeEnd] = findClosingHtmlTag(text, afterOpen, tag);
                    if (closeStart >= afterOpen) {
                        flushPlain();
                        InlineMdState next = state;
                        if (tag == QLatin1String("b") || tag == QLatin1String("strong")) {
                            next.bold = true;
                        } else if (tag == QLatin1String("i") || tag == QLatin1String("em")) {
                            next.italic = true;
                        } else if (tag == QLatin1String("small")) {
                            next.pixelSize = pixelSizeForTier(-1);
                        } else if (tag == QLatin1String("span") || tag == QLatin1String("mark")) {
                            QString styleVal;
                            QRegularExpressionMatch sm = kStyleAttrRe.match(attrs);
                            if (sm.hasMatch()) {
                                styleVal = !sm.captured(1).isEmpty() ? sm.captured(1) : sm.captured(2);
                            }
                            QColor bg = parseCssColorProp(styleVal, {QStringLiteral("background-color"), QStringLiteral("background")});
                            QColor fg = parseCssColorProp(styleVal, {QStringLiteral("color")});
                            if (tag == QLatin1String("mark")) {
                                next.bgColor = bg.isValid() ? bg : theme_.textColors[2];
                                next.fgColor = fg.isValid() ? fg : contrastTextColor(next.bgColor);
                            } else {
                                if (bg.isValid()) {
                                    next.bgColor = bg;
                                    next.fgColor = fg.isValid() ? fg : contrastTextColor(bg);
                                } else if (fg.isValid()) {
                                    next.fgColor = fg;
                                }
                            }
                        }
                        parseMarkdownInline(cursor, text.mid(afterOpen, closeStart - afterOpen), next);
                        i = closeEnd;
                        continue;
                    }
                }
            }

            // 3. Inline code `code` (or ``code``)
            if (text[i] == QLatin1Char('`')) {
                int tickCount = 1;
                while (i + tickCount < len && text[i + tickCount] == QLatin1Char('`')) {
                    ++tickCount;
                }
                QString fence(tickCount, QLatin1Char('`'));
                int j = text.indexOf(fence, i + tickCount);
                if (j > i + tickCount) {
                    flushPlain();
                    InlineMdState next = state;
                    next.isCode = true;
                    emitMarkdownChunk(cursor, text.mid(i + tickCount, j - (i + tickCount)), next);
                    i = j + tickCount;
                    continue;
                }
            }

            // 3B. Markdown link [label](url)
            if (text[i] == QLatin1Char('[')) {
                int closeBracket = text.indexOf(QLatin1Char(']'), i + 1);
                if (closeBracket > i + 1 && closeBracket + 1 < len && text[closeBracket + 1] == QLatin1Char('(')) {
                    int closeParen = text.indexOf(QLatin1Char(')'), closeBracket + 2);
                    if (closeParen > closeBracket + 2) {
                        QString url = text.mid(closeBracket + 2, closeParen - (closeBracket + 2)).trimmed();
                        if (!url.isEmpty() && !url.contains(QLatin1Char(' '))) {
                            flushPlain();
                            InlineMdState next = state;
                            next.anchorHref = url;
                            parseMarkdownInline(cursor, text.mid(i + 1, closeBracket - (i + 1)), next);
                            i = closeParen + 1;
                            continue;
                        }
                    }
                }
            }

            // 3C. Strikethrough ~~text~~
            if (i + 1 < len && text[i] == QLatin1Char('~') && text[i + 1] == QLatin1Char('~') &&
                i + 2 < len && !text[i + 2].isSpace()) {
                int j = text.indexOf(QStringLiteral("~~"), i + 2);
                if (j > i + 2 && !text[j - 1].isSpace()) {
                    flushPlain();
                    InlineMdState next = state;
                    next.strike = true;
                    parseMarkdownInline(cursor, text.mid(i + 2, j - (i + 2)), next);
                    i = j + 2;
                    continue;
                }
            }

            // 3D. Obsidian highlight ==text==
            if (i + 1 < len && text[i] == QLatin1Char('=') && text[i + 1] == QLatin1Char('=') &&
                i + 2 < len && !text[i + 2].isSpace()) {
                int j = text.indexOf(QStringLiteral("=="), i + 2);
                if (j > i + 2 && !text[j - 1].isSpace()) {
                    flushPlain();
                    InlineMdState next = state;
                    next.bgColor = theme_.textColors[2];
                    next.fgColor = contrastTextColor(next.bgColor);
                    parseMarkdownInline(cursor, text.mid(i + 2, j - (i + 2)), next);
                    i = j + 2;
                    continue;
                }
            }

            // 4. ***bold+italic***
            if (i + 2 < len && text[i] == QLatin1Char('*') && text[i + 1] == QLatin1Char('*') && text[i + 2] == QLatin1Char('*') &&
                i + 3 < len && !text[i + 3].isSpace()) {
                int j = text.indexOf(QStringLiteral("***"), i + 3);
                while (j != -1 && (text[j - 1].isSpace() || text[j - 1] == QLatin1Char('\\'))) {
                    j = text.indexOf(QStringLiteral("***"), j + 1);
                }
                if (j > i + 3) {
                    flushPlain();
                    InlineMdState next = state;
                    next.bold = true;
                    next.italic = true;
                    parseMarkdownInline(cursor, text.mid(i + 3, j - (i + 3)), next);
                    i = j + 3;
                    continue;
                }
            }

            // 5. **bold**
            if (i + 1 < len && text[i] == QLatin1Char('*') && text[i + 1] == QLatin1Char('*') &&
                i + 2 < len && !text[i + 2].isSpace()) {
                int j = text.indexOf(QStringLiteral("**"), i + 2);
                while (j != -1 && (text[j - 1].isSpace() || text[j - 1] == QLatin1Char('\\'))) {
                    j = text.indexOf(QStringLiteral("**"), j + 1);
                }
                if (j > i + 2) {
                    flushPlain();
                    InlineMdState next = state;
                    next.bold = true;
                    parseMarkdownInline(cursor, text.mid(i + 2, j - (i + 2)), next);
                    i = j + 2;
                    continue;
                }
            }

            // 6. *italic*
            if (text[i] == QLatin1Char('*') &&
                (i + 1 < len && text[i + 1] != QLatin1Char('*') && !text[i + 1].isSpace())) {
                int j = -1;
                for (int k = i + 1; k < len; ++k) {
                    if (text[k] == QLatin1Char('*') && text[k - 1] != QLatin1Char('\\')) {
                        bool isDouble = (k + 1 < len && text[k + 1] == QLatin1Char('*'));
                        if (isDouble) {
                            ++k; // skip ** inside *...*
                            continue;
                        }
                        if (!text[k - 1].isSpace()) {
                            j = k;
                            break;
                        }
                    }
                }
                if (j > i + 1) {
                    flushPlain();
                    InlineMdState next = state;
                    next.italic = true;
                    parseMarkdownInline(cursor, text.mid(i + 1, j - (i + 1)), next);
                    i = j + 1;
                    continue;
                }
            }

            // 7. __bold__ and _italic_ (only at word boundaries so snake_case stays literal)
            if (text[i] == QLatin1Char('_') && (i == 0 || !isWordChar(text[i - 1]))) {
                if (i + 1 < len && text[i + 1] == QLatin1Char('_') &&
                    i + 2 < len && !text[i + 2].isSpace()) {
                    int j = text.indexOf(QStringLiteral("__"), i + 2);
                    while (j != -1 && (text[j - 1].isSpace() || (j + 2 < len && isWordChar(text[j + 2])))) {
                        j = text.indexOf(QStringLiteral("__"), j + 1);
                    }
                    if (j > i + 2) {
                        flushPlain();
                        InlineMdState next = state;
                        next.bold = true;
                        parseMarkdownInline(cursor, text.mid(i + 2, j - (i + 2)), next);
                        i = j + 2;
                        continue;
                    }
                } else if (i + 1 < len && text[i + 1] != QLatin1Char('_') && !text[i + 1].isSpace()) {
                    int j = -1;
                    for (int k = i + 1; k < len; ++k) {
                        if (text[k] == QLatin1Char('_') && text[k - 1] != QLatin1Char('\\') &&
                            !text[k - 1].isSpace() && (k + 1 >= len || !isWordChar(text[k + 1]))) {
                            j = k;
                            break;
                        }
                    }
                    if (j > i + 1) {
                        flushPlain();
                        InlineMdState next = state;
                        next.italic = true;
                        parseMarkdownInline(cursor, text.mid(i + 1, j - (i + 1)), next);
                        i = j + 1;
                        continue;
                    }
                }
            }

            plainBuf.append(text[i]);
            ++i;
        }
        flushPlain();
    }

    void applyThemeStyle() {
        QPalette pal = palette();
        pal.setColor(QPalette::Base, theme_.background);
        pal.setColor(QPalette::Window, theme_.background);
        pal.setColor(QPalette::Text, theme_.textColors[0]);
        pal.setColor(QPalette::WindowText, theme_.textColors[0]);
        pal.setColor(QPalette::Highlight, theme_.selectionBackground);
        pal.setColor(QPalette::HighlightedText, theme_.selectionText);
        setPalette(pal);

        QString sheet = QString(R"(
            QTextEdit, QTextEdit:focus {
                background-color: %1;
                color: %2;
                border: 0px solid transparent;
                outline: none;
                selection-background-color: %3;
                selection-color: %4;
            }
            QScrollBar:vertical {
                background: %1;
                width: 6px;
                margin: 0px;
            }
            QScrollBar::handle:vertical {
                background: %5;
                min-height: 20px;
                border-radius: 3px;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                height: 0px;
            }
        )")
                            .arg(theme_.background.name(QColor::HexRgb),
                                 theme_.textColors[0].name(QColor::HexRgb),
                                 theme_.selectionBackground.name(QColor::HexRgb),
                                 theme_.selectionText.name(QColor::HexRgb),
                                 theme_.scrollbarColor.name(QColor::HexRgb));
        setStyleSheet(sheet);
    }

    void setLeaderMode(bool active) {
        if (leaderMode_ != active) {
            leaderMode_ = active;
            if (onLeaderModeChanged) {
                onLeaderModeChanged(leaderMode_);
            }
        }
    }

    bool isDividerBlock(const QTextBlock &block) const {
        if (!block.isValid()) return false;
        QString txt = block.text();
        return txt == QLatin1String("---") ||
               (!keys_.dividerTrigger.isEmpty() && txt == keys_.dividerTrigger);
    }

    void removeDividerBlock(const QTextBlock &block) {
        if (!block.isValid()) {
            return;
        }
        QTextCursor c(block);
        c.beginEditBlock();
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        if (c.block().next().isValid()) {
            c.deleteChar();
        } else if (c.block().previous().isValid()) {
            c.deletePreviousChar();
        }
        c.endEditBlock();
        setTextCursor(c);
        applyTypingFormatToCursor();
        viewport()->update();
    }

    void convertTypedTriggerToDivider(QTextCursor cursor, int triggerLen) {
        cursor.beginEditBlock();

        for (int i = 0; i < triggerLen; ++i) {
            cursor.deletePreviousChar();
        }

        if (cursor.positionInBlock() > 0) {
            cursor.insertBlock();
        }

        QTextBlockFormat divBfmt;
        divBfmt.setHeadingLevel(0);
        divBfmt.setProperty(kSmallBlockProperty, false);
        cursor.setBlockFormat(divBfmt);

        QTextCharFormat divFmt;
        divFmt.setBackground(Qt::NoBrush);
        divFmt.setForeground(Qt::transparent);
        cursor.insertText(QStringLiteral("---"), divFmt);

        activeFontSize_ = pixelSizeForTier(0);
        QTextCharFormat textFmt = currentTypingCharFormat();
        cursor.insertBlock(divBfmt, textFmt);
        cursor.setBlockCharFormat(textFmt);
        cursor.setCharFormat(textFmt);

        cursor.endEditBlock();
        setTextCursor(cursor);
        applyTypingFormatToCursor();
        if (onToolbarSyncNeeded) {
            onToolbarSyncNeeded();
        }
        viewport()->update();
    }

    QTextCharFormat currentTypingCharFormat() const {
        QTextCharFormat fmt;
        fmt.setProperty(kInlineCodeProperty, false);
        fmt.setAnchor(false);
        fmt.setAnchorHref(QString());
        fmt.setFontUnderline(false);
        fmt.setFontStrikeOut(false);
        if (highlightMode_) {
            fmt.setBackground(activeColor_);
            fmt.setForeground(contrastTextColor(activeColor_));
        } else {
            fmt.setBackground(Qt::NoBrush);
            fmt.setForeground(activeColor_);
        }
        fmt.setFont(makeFontWithFallback(
            theme_.editorFontFamily,
            activeFontSize_,
            activeBold_ ? QFont::Bold : theme_.editorFontWeight,
            activeItalic_));
        return fmt;
    }

    void applyTypingFormatToCursor() {
        if (textCursor().hasSelection()) {
            return;
        }
        mergeCurrentCharFormat(currentTypingCharFormat());
    }

    ThemeConfig theme_;
    KeybindingsConfig keys_;
    QColor activeColor_;
    int activeColorIndex_ = 0;
    bool activeBold_ = false;
    bool activeItalic_ = false;
    bool highlightMode_ = false;
    bool showLineNumbers_ = false;
    int activeFontSize_ = 16;
    qint64 lastLeaderTriggerMs_ = 0;
    qint64 lastNewTabTriggerMs_ = 0;
    qint64 lastDeleteLineTriggerMs_ = 0;
    qint64 lastSearchTriggerMs_ = 0;
    qint64 lastFindReplaceTriggerMs_ = 0;
    bool leaderMode_ = false;
    bool tabLeaderMode_ = false;
    bool suppressCursorSync_ = false;
    bool pendingDeleteLineKey_ = false;
    int pendingDeleteLineFmtAction_ = -1;
    QTimer *pendingDeleteLineTimer_ = nullptr;
    LineNumberArea *lineNumberArea_ = nullptr;
};

// Bottom-left formatting icon button matching exact Figma SVG icons:
// icon_bold (9x12), icon_italic (12x12), icon_up (9x12), icon_down (8x12)
class FormatIconButton : public QWidget {
public:
    enum class IconType {
        Bold,
        Italic,
        BulletList,
        CheckboxList,
        ArrowUp,
        ArrowDown,
        Highlight,
        Search
    };

    FormatIconButton(IconType type, const ThemeConfig &theme, QWidget *parent = nullptr)
        : QWidget(parent), type_(type), theme_(theme) {
        if (type_ == IconType::Bold) {
            glyphSize_ = QSize(9, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_bold.svg"));
        } else if (type_ == IconType::Italic) {
            glyphSize_ = QSize(12, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_italic.svg"));
        } else if (type_ == IconType::BulletList) {
            glyphSize_ = QSize(13, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_bullet.svg"));
        } else if (type_ == IconType::CheckboxList) {
            glyphSize_ = QSize(12, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_checkbox.svg"));
        } else if (type_ == IconType::ArrowUp) {
            glyphSize_ = QSize(9, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_up.svg"));
        } else if (type_ == IconType::ArrowDown) {
            glyphSize_ = QSize(8, 12);
            svgPath_ = resolveAssetSvgPath(QStringLiteral("icon_down.svg"));
        } else {
            glyphSize_ = QSize(14, 14);
        }
#ifdef Q_OS_ANDROID
        setFixedSize(28, 28);
        glyphSize_ = QSize(qRound(glyphSize_.width() * 1.5), qRound(glyphSize_.height() * 1.5));
#else
        setFixedSize(glyphSize_);
#endif
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
    }

    std::function<void()> onClicked;

    void applyTheme(const ThemeConfig &theme) {
        theme_ = theme;
        update();
    }

    void setActive(bool active) {
        if (active_ != active) {
            active_ = active;
            update();
        }
    }

    void setFormatModeHighlight(bool highlighted) {
        if (highlighted_ != highlighted) {
            highlighted_ = highlighted;
            update();
        }
    }

protected:
    void enterEvent(QEnterEvent *) override {
        hovered_ = true;
        update();
    }

    void leaveEvent(QEvent *) override {
        hovered_ = false;
        update();
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && onClicked) {
            onClicked();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        QColor iconColor;
        if (highlighted_ || active_) {
            iconColor = theme_.activeToolColor;
        } else if (hovered_) {
            iconColor = theme_.hoverTabColor;
        } else {
            iconColor = theme_.activeTabColor;
        }

        if (!svgPath_.isEmpty()) {
            QRect target((width() - glyphSize_.width()) / 2,
                         (height() - glyphSize_.height()) / 2,
                         glyphSize_.width(),
                         glyphSize_.height());
            renderTintedSvg(p, svgPath_, target, iconColor, devicePixelRatioF());
        } else if (type_ == IconType::Highlight) {
            // Simple crisp highlighter square-marker glyph for mobile touch toolbar
            QRectF box((width() - 16.0) / 2.0, (height() - 16.0) / 2.0, 16.0, 16.0);
            p.setPen(QPen(iconColor, 1.8));
            p.setBrush(active_ ? iconColor : Qt::NoBrush);
            p.drawRoundedRect(box, 3.0, 3.0);
        } else if (type_ == IconType::Search) {
            // Simple crisp magnifying-glass glyph for mobile quick search
            p.setPen(QPen(iconColor, 1.8, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            QPointF center(width() / 2.0 - 2.0, height() / 2.0 - 2.0);
            p.drawEllipse(center, 5.5, 5.5);
            p.drawLine(QPointF(center.x() + 4.0, center.y() + 4.0),
                       QPointF(center.x() + 8.5, center.y() + 8.5));
        }
    }

private:
    IconType type_;
    ThemeConfig theme_;
    QString svgPath_;
    QSize glyphSize_{12, 12};
    bool active_ = false;
    bool hovered_ = false;
    bool highlighted_ = false;
};

// 12x12 circular color button matching Figma nodes 1:4, 1:5, 1:7, 1:9
class ColorDotButton : public QWidget {
public:
    ColorDotButton(const QColor &color, const QColor &bgColor, QWidget *parent = nullptr)
        : QWidget(parent), color_(color), bgColor_(bgColor) {
#ifdef Q_OS_ANDROID
        setFixedSize(24, 24);
#else
        setFixedSize(12, 12);
#endif
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }

    std::function<void()> onClicked;

    void setColors(const QColor &color, const QColor &bgColor) {
        color_ = color;
        bgColor_ = bgColor;
        update();
    }

    void setColorModeHighlight(bool highlighted) {
        if (highlighted_ != highlighted) {
            highlighted_ = highlighted;
            update();
        }
    }

    void setSquareMode(bool square) {
        if (squareMode_ != square) {
            squareMode_ = square;
            update();
        }
    }

    void setActiveSwatch(bool active) {
        if (activeSwatch_ != active) {
            activeSwatch_ = active;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(color_);

        const qreal sz = static_cast<qreal>(width());
        if (squareMode_) {
            p.drawRoundedRect(QRectF(0.0, 0.0, sz, sz), sz * 0.125, sz * 0.125);
        } else {
            p.drawEllipse(QRectF(0.0, 0.0, sz, sz));
        }

        // Small swatch_marker (#212421) circle in the center of the active swatch in both modes
        if (activeSwatch_) {
            p.setPen(Qt::NoPen);
            p.setBrush(bgColor_);
            const qreal dot = sz / 3.0;
            p.drawEllipse(QRectF(dot, dot, dot, dot));
        }

        // Subtle inner ring indicator when 'jj' leader mode is waiting for a key
        if (highlighted_) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(bgColor_, 1.6));
            const qreal inset = sz / 6.0;
            const qreal inner = sz - 2.0 * inset;
            if (squareMode_) {
                p.drawRoundedRect(QRectF(inset, inset, inner, inner), 1.0, 1.0);
            } else {
                p.drawEllipse(QRectF(inset, inset, inner, inner));
            }
        }
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && onClicked) {
            onClicked();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

private:
    QColor color_;
    QColor bgColor_;
    bool highlighted_ = false;
    bool squareMode_ = false;
    bool activeSwatch_ = false;
};

// Custom top header bar matching Figma wireframe (pad_frame=20, header height=17, total height=37)
class HeaderTabBar : public QWidget {
public:
    explicit HeaderTabBar(const ThemeConfig &theme, QWidget *parent = nullptr)
        : QWidget(parent), theme_(theme) {
#ifdef Q_OS_ANDROID
        setFixedHeight(48);
#else
        setFixedHeight(37);
#endif
        setMouseTracking(true);
        addIconPath_ = resolveAssetSvgPath(QStringLiteral("icon_add.svg"));

        inlineEditor_ = new QLineEdit(this);
        inlineEditor_->hide();
        inlineEditor_->setFrame(false);
#ifdef Q_OS_ANDROID
        inlineEditor_->setInputMethodHints(Qt::ImhNoPredictiveText);
#endif
        inlineEditor_->installEventFilter(this);
        connect(inlineEditor_, &QLineEdit::editingFinished, this, [this]() {
            finishRename(true);
        });

        applyTheme(theme_);
    }

    std::function<void(int)> onTabSelected;
    std::function<void(int)> onTabClosed;
    std::function<void(int, const QString &)> onTabRenamed;
    std::function<void()> onNewTabRequested;

    void applyTheme(const ThemeConfig &theme) {
        theme_ = theme;
        font_ = makeFontWithFallback(
            theme_.headerFontFamily, theme_.headerFontSize, theme_.headerFontWeight);
        inlineEditor_->setFont(font_);
        inlineEditor_->setStyleSheet(QString(R"(
            QLineEdit {
                background-color: %1;
                color: %2;
                border: 1px solid %3;
                border-radius: 2px;
                padding: 0px 2px;
                selection-background-color: %4;
            }
        )")
                                         .arg(theme_.selectionBackground.name(QColor::HexRgb),
                                              theme_.activeTabColor.name(QColor::HexRgb),
                                              theme_.plusHoverColor.name(QColor::HexRgb),
                                              theme_.selectionBackground.name(QColor::HexRgb)));
        update();
    }

    void setTabs(const QStringList &titles, int currentIndex) {
        titles_ = titles;
        currentIndex_ = currentIndex;
        update();
    }

    void setCurrentIndex(int index) {
        if (currentIndex_ != index) {
            currentIndex_ = index;
            update();
        }
    }

    void setTabTitle(int index, const QString &title) {
        if (index >= 0 && index < titles_.size()) {
            titles_[index] = title;
            update();
        }
    }

    void startRename(int index) {
        if (index < 0 || index >= titles_.size()) {
            return;
        }
        QList<TabLayout> layouts = computeLayouts();
        if (index >= layouts.size()) {
            return;
        }
        editingIndex_ = index;
        activeRename_ = true;

        QRect r = layouts[index].textRect.adjusted(-2, -2, 24, 2);
        inlineEditor_->setGeometry(r);
        inlineEditor_->setText(titles_[index]);
        inlineEditor_->selectAll();
        inlineEditor_->show();
        inlineEditor_->raise();
        inlineEditor_->setFocus();
    }

    QLineEdit *activeInlineEditor() const {
        return (inlineEditor_ && inlineEditor_->isVisible()) ? inlineEditor_ : nullptr;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), theme_.background);
        p.setFont(font_);

        QList<TabLayout> layouts = computeLayouts();
        QFont inactiveFont = makeFontWithFallback(
            theme_.headerFontFamily, theme_.headerFontSize, QFont::Normal);

        for (int i = 0; i < layouts.size(); ++i) {
            const TabLayout &tl = layouts[i];
            bool isSelected = (i == currentIndex_);
            bool isHovered = (i == hoveredTabIndex_);

            p.setFont(isSelected ? font_ : inactiveFont);
            QColor textColor = isSelected
                                   ? theme_.activeTabColor
                                   : (isHovered ? theme_.hoverTabColor
                                                : theme_.inactiveTabColor);
            p.setPen(textColor);
            p.drawText(tl.textRect, Qt::AlignLeft | Qt::AlignVCenter, elideTabLabel(titles_[i]));

#ifdef Q_OS_ANDROID
            if (isSelected || isHovered) {
                p.setFont(font_);
                QColor closeColor = closeHovered_ ? theme_.activeTabColor : theme_.hoverTabColor;
                p.setPen(closeColor);
                p.drawText(tl.closeRect, Qt::AlignCenter, QStringLiteral("×"));
            }
#else
            if (isHovered) {
                p.setFont(font_);
                QColor closeColor = closeHovered_ ? theme_.activeTabColor : theme_.hoverTabColor;
                p.setPen(closeColor);
                p.drawText(tl.closeRect, Qt::AlignCenter, QStringLiteral("×"));
            }
#endif
        }

        QRect plusR = plusButtonRect();
        QColor plusTint = plusHovered_ ? theme_.plusHoverColor : theme_.plusColor;
        if (!addIconPath_.isEmpty()) {
            renderTintedSvg(p, addIconPath_, plusR, plusTint, devicePixelRatioF());
        } else {
            p.setFont(font_);
            p.setPen(plusTint);
            p.drawText(plusR, Qt::AlignCenter, QStringLiteral("+"));
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        QPoint pos = event->pos();
        bool newPlusHover = plusHitRect().contains(pos);
        int newHoveredTab = -1;
        bool newCloseHover = false;

        QList<TabLayout> layouts = computeLayouts();
        for (int i = 0; i < layouts.size(); ++i) {
            if (layouts[i].hitRect.contains(pos)) {
                newHoveredTab = i;
                newCloseHover = layouts[i].closeRect.contains(pos);
                break;
            }
        }

        if (newPlusHover || newHoveredTab >= 0) {
            setCursor(Qt::PointingHandCursor);
        } else {
            unsetCursor();
        }

        if (newPlusHover != plusHovered_ ||
            newHoveredTab != hoveredTabIndex_ ||
            newCloseHover != closeHovered_) {
            plusHovered_ = newPlusHover;
            hoveredTabIndex_ = newHoveredTab;
            closeHovered_ = newCloseHover;
            update();
        }
    }

    void leaveEvent(QEvent *) override {
        plusHovered_ = false;
        hoveredTabIndex_ = -1;
        closeHovered_ = false;
        unsetCursor();
        update();
    }

    void mousePressEvent(QMouseEvent *event) override {
        QPoint pos = event->pos();
        if (event->button() == Qt::LeftButton) {
            if (plusHitRect().contains(pos)) {
                if (onNewTabRequested) {
                    onNewTabRequested();
                }
                event->accept();
                return;
            }

            QList<TabLayout> layouts = computeLayouts();
            for (int i = 0; i < layouts.size(); ++i) {
                if (layouts[i].hitRect.contains(pos)) {
                    if (layouts[i].closeRect.contains(pos)) {
                        if (onTabClosed) {
                            onTabClosed(i);
                        }
                    } else if (i != currentIndex_ && onTabSelected) {
                        onTabSelected(i);
                    }
                    event->accept();
                    return;
                }
            }
        } else if (event->button() == Qt::MiddleButton) {
            QList<TabLayout> layouts = computeLayouts();
            for (int i = 0; i < layouts.size(); ++i) {
                if (layouts[i].hitRect.contains(pos)) {
                    if (onTabClosed) {
                        onTabClosed(i);
                    }
                    event->accept();
                    return;
                }
            }
        }
        QWidget::mousePressEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            QPoint pos = event->pos();
            if (plusHitRect().contains(pos)) {
                return;
            }
            QList<TabLayout> layouts = computeLayouts();
            for (int i = 0; i < layouts.size(); ++i) {
                if (layouts[i].textRect.contains(pos)) {
                    startRename(i);
                    event->accept();
                    return;
                }
            }
            if (onNewTabRequested) {
                onNewTabRequested();
                event->accept();
                return;
            }
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    bool event(QEvent *e) override {
        if (e->type() == QEvent::ToolTip) {
            auto *he = static_cast<QHelpEvent *>(e);
            QPoint pos = he->pos();
            if (plusHitRect().contains(pos)) {
                QToolTip::showText(he->globalPos(), QStringLiteral("New Tab (jj + t)"), this, plusHitRect());
                return true;
            }
            QList<TabLayout> layouts = computeLayouts();
            for (int i = 0; i < layouts.size(); ++i) {
                if (layouts[i].hitRect.contains(pos)) {
                    QToolTip::showText(he->globalPos(), titles_[i], this, layouts[i].hitRect);
                    return true;
                }
            }
            QToolTip::hideText();
            e->ignore();
            return true;
        }
        return QWidget::event(e);
    }

    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == inlineEditor_ && event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Escape) {
                finishRename(false);
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    struct TabLayout {
        QRect textRect;
        QRect closeRect;
        QRect hitRect;
    };

    // Figma node 10:296 ("icon_add"): 14x14 right-aligned inside 20px frame padding, vertically centered in y=20..37
    QRect plusButtonRect() const {
#ifdef Q_OS_ANDROID
        return QRect(width() - 16 - 20, 14, 20, 20);
#else
        return QRect(width() - 20 - 14, 21, 14, 14);
#endif
    }

    QRect plusHitRect() const {
#ifdef Q_OS_ANDROID
        return plusButtonRect().adjusted(-10, -10, 10, 10);
#else
        return plusButtonRect().adjusted(-6, -4, 6, 4);
#endif
    }

    static QString elideTabLabel(const QString &title) {
        constexpr int kMaxChars = 16;
        if (title.size() > kMaxChars) {
            return title.left(kMaxChars) + QStringLiteral("...");
        }
        return title;
    }

    // Figma header: x = 20, y = 20, height = 17, gap = 20px between tabs
    QList<TabLayout> computeLayouts() const {
        QList<TabLayout> list;
        QFontMetrics fm(font_);
#ifdef Q_OS_ANDROID
        int h = std::max(28, fm.height() + 6);
        int topY = (height() - h) / 2;
        int x = 16;
        int maxRight = width() - 56;
        for (int i = 0; i < titles_.size(); ++i) {
            QString display = elideTabLabel(titles_[i]);
            int textW = std::max(28, fm.horizontalAdvance(display) + 4);
            if (x + textW > maxRight && i > 0) {
                break;
            }
            QRect textR(x, topY, textW, h);
            QRect closeR(x + textW + 2, topY, 24, h);
            QRect hitR(x - 4, 4, textW + 30, height() - 8);
            list.append(TabLayout{textR, closeR, hitR});
            x += textW + 32;
        }
#else
        int h = std::max(17, fm.height());
        int x = 20;
        int maxRight = width() - 46;
        for (int i = 0; i < titles_.size(); ++i) {
            QString display = elideTabLabel(titles_[i]);
            int textW = std::max(24, fm.horizontalAdvance(display) + 2);
            if (x + textW > maxRight && i > 0) {
                break;
            }
            QRect textR(x, 20, textW, h);
            QRect closeR(x + textW + 2, 20, 14, h);
            QRect hitR(x - 2, 16, textW + 18, h + 8);
            list.append(TabLayout{textR, closeR, hitR});
            x += textW + 20;
        }
#endif
        return list;
    }

    void finishRename(bool commit) {
        if (!activeRename_) {
            return;
        }
        activeRename_ = false;
        int idx = editingIndex_;
        editingIndex_ = -1;
        QString newText = inlineEditor_->text();
        inlineEditor_->hide();

        if (commit && idx >= 0 && idx < titles_.size() && onTabRenamed) {
            onTabRenamed(idx, newText);
        }
    }

    ThemeConfig theme_;
    QFont font_;
    QString addIconPath_;
    QStringList titles_;
    int currentIndex_ = 0;
    int hoveredTabIndex_ = -1;
    bool closeHovered_ = false;
    bool plusHovered_ = false;
    QLineEdit *inlineEditor_ = nullptr;
    int editingIndex_ = -1;
    bool activeRename_ = false;
};

// Searchable quick-open overlay showing all .txt files in the Mimenotes directory (triggered by "//")
class QuickSearchOverlay : public QWidget {
public:
    struct NoteEntry {
        QString title;
        QString dateLabel;
        QString filePath;
        QString preview;
        QString fullTextLower;
    };

    explicit QuickSearchOverlay(const ThemeConfig &theme, QWidget *parent = nullptr)
        : QWidget(parent), theme_(theme) {
        hide();

        card_ = new QWidget(this);
        card_->setObjectName("searchCard");
        auto *cardLayout = new QVBoxLayout(card_);
        cardLayout->setContentsMargins(12, 10, 12, 10);
        cardLayout->setSpacing(8);

        searchInput_ = new QLineEdit(card_);
        searchInput_->setPlaceholderText("Search notes...");
        searchInput_->setFrame(false);
#ifdef Q_OS_ANDROID
        searchInput_->setInputMethodHints(Qt::ImhNoPredictiveText);
#endif
        searchInput_->installEventFilter(this);

        resultsList_ = new QListWidget(card_);
        resultsList_->setFrameStyle(QFrame::NoFrame);
        resultsList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        resultsList_->setFocusPolicy(Qt::NoFocus);

        cardLayout->addWidget(searchInput_);
        cardLayout->addWidget(resultsList_);

        connect(searchInput_, &QLineEdit::textChanged, this, [this](const QString &text) {
            populateFiltered(text);
        });
        connect(resultsList_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            activateItem(item);
        });
        connect(resultsList_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
            activateItem(item);
        });

        applyTheme(theme_);
    }

    std::function<void(const QString &)> onFileSelected;
    std::function<void()> onDismissed;

    QLineEdit *activeSearchInput() const {
        return isVisible() ? searchInput_ : nullptr;
    }

    void applyTheme(const ThemeConfig &theme) {
        theme_ = theme;
        QFont inputFont = makeFontWithFallback(theme_.headerFontFamily, 14, QFont::Normal);
        QFont listFont = makeFontWithFallback(theme_.headerFontFamily, 13, QFont::Normal);
        searchInput_->setFont(inputFont);
        resultsList_->setFont(listFont);

        QColor cardBg = theme_.background.lightness() < 128
                            ? theme_.background.lighter(118)
                            : theme_.background.darker(104);
        QColor borderCol = theme_.selectionBackground.lighter(125);

        card_->setStyleSheet(QString(R"(
            QWidget#searchCard {
                background-color: %1;
                border: 1px solid %2;
                border-radius: 8px;
            }
            QLineEdit, QLineEdit:focus {
                background-color: %3;
                color: %4;
                border: 0px solid transparent;
                outline: none;
                border-radius: 4px;
                padding: 6px 8px;
                selection-background-color: %5;
            }
            QListWidget {
                background-color: transparent;
                color: %4;
                outline: none;
            }
            QListWidget::item {
                padding: 6px 8px;
                border-radius: 4px;
            }
            QListWidget::item:selected {
                background-color: %5;
                color: %4;
            }
            QListWidget::item:hover:!selected {
                background-color: %3;
            }
        )")
                                 .arg(cardBg.name(QColor::HexRgb),
                                      borderCol.name(QColor::HexRgb),
                                      theme_.background.name(QColor::HexRgb),
                                      theme_.activeTabColor.name(QColor::HexRgb),
                                      theme_.selectionBackground.name(QColor::HexRgb)));
    }

    void openForDirectory(const QString &notesDir) {
        entries_.clear();
        QDir dir(notesDir);
        QStringList files = dir.entryList(QStringList() << "*.md" << "*.txt", QDir::Files, QDir::Name | QDir::Reversed);
        for (const QString &fname : files) {
            QString fullPath = dir.filePath(fname);
            QString title = extractDisplayTitle(fullPath);
            QString dateLabel = extractDateLabel(fullPath);
            QString content;
            QFile f(fullPath);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&f);
                content = in.readAll();
            }
            QString preview;
            for (const QString &line : content.split('\n')) {
                QString trimmed = line.trimmed();
                if (!trimmed.isEmpty() && trimmed != QLatin1String("---")) {
                    QString cleaned = stripMarkdownForPreview(trimmed);
                    if (!cleaned.isEmpty()) {
                        preview = cleaned.left(48);
                        break;
                    }
                }
            }
            entries_.append(NoteEntry{title, dateLabel, fullPath, preview, content.toLower()});
        }

        if (parentWidget()) {
            setGeometry(parentWidget()->rect());
        }
        positionCard();
        searchInput_->clear();
        populateFiltered(QString());
        show();
        raise();
        searchInput_->setFocus();
    }

    void dismiss() {
        if (!isVisible()) return;
        hide();
        if (onDismissed) {
            onDismissed();
        }
    }

    void syncGeometry() {
        if (parentWidget()) {
            setGeometry(parentWidget()->rect());
            positionCard();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(0, 0, 0, 115));
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (!card_->geometry().contains(event->pos())) {
            dismiss();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == searchInput_ && event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            int key = ke->key();
            bool ctrl = ke->modifiers() & Qt::ControlModifier;

            if (key == Qt::Key_Escape) {
                dismiss();
                return true;
            }
            if (key == Qt::Key_Down || (ctrl && (key == Qt::Key_J || key == Qt::Key_N))) {
                moveSelection(1);
                return true;
            }
            if (key == Qt::Key_Up || (ctrl && (key == Qt::Key_K || key == Qt::Key_P))) {
                moveSelection(-1);
                return true;
            }
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                if (auto *item = resultsList_->currentItem()) {
                    activateItem(item);
                } else {
                    dismiss();
                }
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    void positionCard() {
        int cardW = std::min(400, std::max(240, width() - 40));
        int cardH = std::min(280, std::max(140, height() - 88));
        int x = (width() - cardW) / 2;
        int y = 44;
        card_->setGeometry(x, y, cardW, cardH);
    }

    void populateFiltered(const QString &query) {
        resultsList_->clear();
        QString q = query.trimmed().toLower();
        for (const NoteEntry &entry : entries_) {
            bool matches = q.isEmpty() ||
                           entry.title.toLower().contains(q) ||
                           entry.dateLabel.contains(q) ||
                           entry.fullTextLower.contains(q);
            if (!matches) continue;

            QString header = entry.dateLabel.isEmpty()
                                 ? entry.title
                                 : QString("%1  (%2)").arg(entry.title, entry.dateLabel);
            QString label = entry.preview.isEmpty()
                                ? header
                                : QString("%1   —   %2").arg(header, entry.preview);
            auto *item = new QListWidgetItem(label, resultsList_);
            item->setData(Qt::UserRole, entry.filePath);
            item->setToolTip(entry.filePath);
        }
        if (resultsList_->count() > 0) {
            resultsList_->setCurrentRow(0);
        }
    }

    void moveSelection(int delta) {
        int count = resultsList_->count();
        if (count <= 0) return;
        int row = resultsList_->currentRow();
        int next = (row < 0) ? 0 : (row + delta + count) % count;
        resultsList_->setCurrentRow(next);
    }

    void activateItem(QListWidgetItem *item) {
        if (!item) return;
        QString path = item->data(Qt::UserRole).toString();
        hide();
        if (onFileSelected && !path.isEmpty()) {
            onFileSelected(path);
        }
    }

    ThemeConfig theme_;
    QWidget *card_ = nullptr;
    QLineEdit *searchInput_ = nullptr;
    QListWidget *resultsList_ = nullptr;
    QList<NoteEntry> entries_;
};

// Minimalist Vim-style Find & Replace floating command bar triggered via "//" (or Ctrl+F):
//   /term           -> live-highlights all occurrences of term (Enter / Down / Up navigates)
//   /needle/replace -> live-highlights all occurrences of needle; Enter replaces all atomically
class FindReplaceBar : public QWidget {
public:
    struct ParsedQuery {
        QString needle;
        QString replacement;
        bool hasReplace = false;
    };

    explicit FindReplaceBar(const ThemeConfig &theme, QWidget *parent = nullptr)
        : QWidget(parent), theme_(theme) {
        hide();
        setObjectName("findReplaceBar");

        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(12, 6, 12, 6);
        layout->setSpacing(6);

        promptLabel_ = new QLabel(QStringLiteral("/"), this);
        promptLabel_->setObjectName("findPrompt");

        input_ = new QLineEdit(this);
        input_->setPlaceholderText(QStringLiteral("find (* wildcard)  or  needle/replace"));
        input_->setFrame(false);
#ifdef Q_OS_ANDROID
        input_->setInputMethodHints(Qt::ImhNoPredictiveText);
#endif
        input_->installEventFilter(this);

        statusLabel_ = new QLabel(this);
        statusLabel_->setObjectName("findStatus");

        layout->addWidget(promptLabel_);
        layout->addWidget(input_, 1);
        layout->addWidget(statusLabel_);

        connect(input_, &QLineEdit::textChanged, this, [this](const QString &raw) {
            currentMatchIdx_ = 0;
            ParsedQuery q = parseQuery(raw);
            int count = 0;
            if (onQueryChanged) {
                count = onQueryChanged(q.needle, currentMatchIdx_);
            }
            matchCount_ = count;
            updateStatusText(q);
        });

        applyTheme(theme_);
    }

    std::function<int(const QString &, int)> onQueryChanged;
    std::function<void(const QString &, int)> onCommitFind;
    std::function<int(const QString &, const QString &)> onReplaceAll;
    std::function<void()> onDismissed;

    QLineEdit *activeInput() const {
        return isVisible() ? input_ : nullptr;
    }

    static ParsedQuery parseQuery(const QString &raw) {
        ParsedQuery out;
        QString current;
        bool inReplace = false;
        for (int i = 0; i < raw.size(); ++i) {
            QChar ch = raw.at(i);
            if (ch == QLatin1Char('\\') && i + 1 < raw.size() && raw.at(i + 1) == QLatin1Char('/')) {
                current.append(QLatin1Char('/'));
                ++i;
                continue;
            }
            if (!inReplace && ch == QLatin1Char('/')) {
                out.needle = current;
                current.clear();
                inReplace = true;
                out.hasReplace = true;
                continue;
            }
            current.append(ch);
        }
        if (inReplace) {
            out.replacement = current;
        } else {
            out.needle = current;
        }
        return out;
    }

    void applyTheme(const ThemeConfig &theme) {
        theme_ = theme;
        QFont monoFont = makeFontWithFallback(QStringLiteral("JetBrainsMono Nerd Font"), 13, QFont::Medium);
        QFont promptFont = makeFontWithFallback(QStringLiteral("JetBrainsMono Nerd Font"), 14, QFont::Bold);
        QFont statusFont = makeFontWithFallback(theme_.headerFontFamily, 11, QFont::Medium);

        promptLabel_->setFont(promptFont);
        input_->setFont(monoFont);
        statusLabel_->setFont(statusFont);

        QColor barBg = theme_.background.lightness() < 128
                           ? theme_.background.lighter(122)
                           : theme_.background.darker(105);
        QColor borderCol = theme_.selectionBackground.lighter(130);

        setStyleSheet(QString(R"(
            QWidget#findReplaceBar {
                background-color: %1;
                border: 1px solid %2;
                border-radius: 8px;
            }
            QLabel#findPrompt {
                color: %3;
                background: transparent;
            }
            QLabel#findStatus {
                color: %4;
                background: transparent;
            }
            QLineEdit, QLineEdit:focus {
                background: transparent;
                color: %5;
                border: 0px solid transparent;
                outline: none;
                selection-background-color: %6;
            }
        )")
                          .arg(barBg.name(QColor::HexRgb),
                               borderCol.name(QColor::HexRgb),
                               theme_.activeToolColor.name(QColor::HexRgb),
                               theme_.inactiveTabColor.name(QColor::HexArgb),
                               theme_.activeTabColor.name(QColor::HexRgb),
                               theme_.selectionBackground.name(QColor::HexRgb)));
    }

    void syncGeometry() {
        if (!parentWidget()) return;
        int pw = parentWidget()->width();
        int ph = parentWidget()->height();
        int marginX = 20;
        int barH = 38;
        int barW = std::max(200, pw - marginX * 2);
#ifdef Q_OS_ANDROID
        int bottomOffset = 56;
#else
        int bottomOffset = 46;
#endif
        setGeometry(marginX, std::max(44, ph - bottomOffset - barH), barW, barH);
    }

    void openBar() {
        syncGeometry();
        currentMatchIdx_ = 0;
        matchCount_ = 0;
        input_->clear();
        statusLabel_->clear();
        show();
        raise();
        input_->setFocus();
    }

    void dismiss() {
        if (!isVisible()) return;
        hide();
        input_->clear();
        statusLabel_->clear();
        matchCount_ = 0;
        currentMatchIdx_ = 0;
        if (onDismissed) {
            onDismissed();
        }
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == input_ && event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            int key = ke->key();
            if (key == Qt::Key_Escape) {
                dismiss();
                return true;
            }
            if (key == Qt::Key_Down) {
                stepMatch(1);
                return true;
            }
            if (key == Qt::Key_Up) {
                stepMatch(-1);
                return true;
            }
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                ParsedQuery q = parseQuery(input_->text());
                if (q.hasReplace && !q.needle.isEmpty()) {
                    if (onReplaceAll) {
                        onReplaceAll(q.needle, q.replacement);
                    }
                    hide();
                    input_->clear();
                    statusLabel_->clear();
                    matchCount_ = 0;
                    currentMatchIdx_ = 0;
                    if (onDismissed) {
                        onDismissed();
                    }
                } else if (!q.needle.isEmpty() && matchCount_ > 0) {
                    if (ke->modifiers() & Qt::ShiftModifier) {
                        stepMatch(-1);
                    } else {
                        stepMatch(1);
                    }
                }
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    void stepMatch(int delta) {
        ParsedQuery q = parseQuery(input_->text());
        if (q.needle.isEmpty() || matchCount_ <= 0) return;
        currentMatchIdx_ = ((currentMatchIdx_ + delta) % matchCount_ + matchCount_) % matchCount_;
        if (onQueryChanged) {
            matchCount_ = onQueryChanged(q.needle, currentMatchIdx_);
        }
        updateStatusText(q);
    }

    void updateStatusText(const ParsedQuery &q) {
        if (q.needle.isEmpty()) {
            statusLabel_->clear();
            return;
        }
        if (q.hasReplace) {
            if (matchCount_ > 0) {
                statusLabel_->setText(QString("%1 · ↵ replace").arg(matchCount_));
            } else {
                statusLabel_->setText(QStringLiteral("0 matches"));
            }
        } else {
            if (matchCount_ > 0) {
                statusLabel_->setText(QString("%1/%2").arg(currentMatchIdx_ + 1).arg(matchCount_));
            } else {
                statusLabel_->setText(QStringLiteral("0/0"));
            }
        }
    }

    ThemeConfig theme_;
    QLabel *promptLabel_ = nullptr;
    QLineEdit *input_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    int currentMatchIdx_ = 0;
    int matchCount_ = 0;
};

class NotepadWindow : public QMainWindow {
public:
    NotepadWindow(const AppConfig &appConfig,
                  const QString &explicitNotesDir,
                  const QString &explicitConfigPath,
                  const QString &themeOverride)
        : appConfig_(appConfig),
          explicitConfigPath_(explicitConfigPath),
          themeOverride_(themeOverride) {
        setWindowTitle("Mime Notes");

        if (!explicitNotesDir.isEmpty()) {
            notesDir_ = QDir::cleanPath(expandTilde(explicitNotesDir));
        } else if (!appConfig_.notesDir.isEmpty()) {
            notesDir_ = QDir::cleanPath(appConfig_.notesDir);
        } else {
            notesDir_ = defaultNotesDirectory();
        }

        resize(appConfig_.theme.windowWidth, appConfig_.theme.windowHeight);
        ensureDirectories();

        fontPixelSize_ = appConfig_.theme.editorFontSize;
        rebuildEditorFont();

        centralRoot_ = new QWidget(this);
        centralRoot_->setObjectName("centralRoot");
        setCentralWidget(centralRoot_);

        auto *mainLayout = new QVBoxLayout(centralRoot_);
        mainLayout->setContentsMargins(0, 0, 0, 0);
        mainLayout->setSpacing(0);

        headerBar_ = new HeaderTabBar(appConfig_.theme, centralRoot_);
        mainLayout->addWidget(headerBar_);

        auto *editorContainer = new QWidget(centralRoot_);
        auto *editorLayout = new QVBoxLayout(editorContainer);
        editorLayout->setContentsMargins(20, 20, 20, 20);
        editorLayout->setSpacing(0);

        editorStack_ = new QStackedWidget(editorContainer);
        editorLayout->addWidget(editorStack_);
        mainLayout->addWidget(editorContainer, 1);

        // Footer matching Figma node 10:263 ("footer"):
        // x = 20, y = 435 in 484x467 (20px left/right/bottom padding, height = 12)
        // - Lower-left ("format"): 4 SVG icons (9x12, 12x12, 9x12, 8x12) with 20px gap
        // - Lower-right ("swatches"): 4 swatches (12x12, 16px gap, total 96x12)
        auto *bottomBar = new QWidget(centralRoot_);
#ifdef Q_OS_ANDROID
        bottomBar->setFixedHeight(48);
        auto *bottomLayout = new QHBoxLayout(bottomBar);
        bottomLayout->setContentsMargins(16, 4, 16, 12);
        bottomLayout->setSpacing(0);

        auto *formatRow = new QWidget(bottomBar);
        formatRow->setFixedHeight(32);
        auto *formatLayout = new QHBoxLayout(formatRow);
        formatLayout->setContentsMargins(0, 0, 0, 0);
        formatLayout->setSpacing(8);
#else
        bottomBar->setFixedHeight(32); // 12px footer + 20px bottom padding
        auto *bottomLayout = new QHBoxLayout(bottomBar);
        bottomLayout->setContentsMargins(20, 0, 20, 20);
        bottomLayout->setSpacing(0);

        // Lower-left formatting icons row (gap = 20px)
        auto *formatRow = new QWidget(bottomBar);
        formatRow->setFixedHeight(12);
        auto *formatLayout = new QHBoxLayout(formatRow);
        formatLayout->setContentsMargins(0, 0, 0, 0);
        formatLayout->setSpacing(20);
#endif

        formatButtons_[0] = new FormatIconButton(FormatIconButton::IconType::Bold, appConfig_.theme, formatRow);
        formatButtons_[0]->setToolTip("Bold (jj + a)");
        formatButtons_[0]->onClicked = [this]() {
            if (auto *ed = currentEditor()) {
                ed->toggleBold();
                ed->setFocus();
            }
        };

        formatButtons_[1] = new FormatIconButton(FormatIconButton::IconType::Italic, appConfig_.theme, formatRow);
        formatButtons_[1]->setToolTip("Italic (jj + s)");
        formatButtons_[1]->onClicked = [this]() {
            if (auto *ed = currentEditor()) {
                ed->toggleItalic();
                ed->setFocus();
            }
        };

        formatButtons_[2] = new FormatIconButton(FormatIconButton::IconType::BulletList, appConfig_.theme, formatRow);
        formatButtons_[2]->setToolTip("Bullet List (jj + d)");
        formatButtons_[2]->onClicked = [this]() {
            if (auto *ed = currentEditor()) {
                ed->toggleBulletList();
                ed->setFocus();
            }
        };

        formatButtons_[3] = new FormatIconButton(FormatIconButton::IconType::CheckboxList, appConfig_.theme, formatRow);
        formatButtons_[3]->setToolTip("Checkbox List (jj + f)");
        formatButtons_[3]->onClicked = [this]() {
            if (auto *ed = currentEditor()) {
                ed->toggleCheckboxList();
                ed->setFocus();
            }
        };

        for (int i = 0; i < 4; ++i) {
            formatLayout->addWidget(formatButtons_[i]);
        }

#ifdef Q_OS_ANDROID
        mobileHighlightBtn_ = new FormatIconButton(FormatIconButton::IconType::Highlight, appConfig_.theme, formatRow);
        mobileHighlightBtn_->setToolTip("Toggle Highlighter Mode");
        mobileHighlightBtn_->onClicked = [this]() {
            if (auto *ed = currentEditor()) {
                ed->toggleHighlightMode();
                ed->setFocus();
            }
        };
        formatLayout->addWidget(mobileHighlightBtn_);

        mobileSearchBtn_ = new FormatIconButton(FormatIconButton::IconType::Search, appConfig_.theme, formatRow);
        mobileSearchBtn_->setToolTip("Search Notes");
        mobileSearchBtn_->onClicked = [this]() {
            openSearchOverlay();
        };
        formatLayout->addWidget(mobileSearchBtn_);
#endif

        // Lower-right 4 color dots (96 x 12 on desktop, 132 x 24 on Android)
        auto *colorsRow = new QWidget(bottomBar);
#ifdef Q_OS_ANDROID
        colorsRow->setFixedSize(132, 24);
        auto *colorsLayout = new QHBoxLayout(colorsRow);
        colorsLayout->setContentsMargins(0, 0, 0, 0);
        colorsLayout->setSpacing(12);
#else
        colorsRow->setFixedSize(96, 12);
        auto *colorsLayout = new QHBoxLayout(colorsRow);
        colorsLayout->setContentsMargins(0, 0, 0, 0);
        colorsLayout->setSpacing(16);
#endif

        for (int i = 0; i < 4; ++i) {
            const QColor &col = appConfig_.theme.textColors[i];
            auto *btn = new ColorDotButton(col, appConfig_.theme.background, colorsRow);
            btn->onClicked = [this, i]() {
                applyColorSlotToCurrentEditor(i);
            };
            colorButtons_[i] = btn;
            colorsLayout->addWidget(btn);
        }

        bottomLayout->addWidget(formatRow, 0, Qt::AlignLeft | Qt::AlignVCenter);
        bottomLayout->addStretch(1);
        bottomLayout->addWidget(colorsRow, 0, Qt::AlignRight | Qt::AlignVCenter);
        mainLayout->addWidget(bottomBar);

        applyWindowThemeStyle();

        // Debounced auto-save timer (300ms after typing stops)
        autoSaveTimer_ = new QTimer(this);
        autoSaveTimer_->setSingleShot(true);
        autoSaveTimer_->setInterval(300);
        connect(autoSaveTimer_, &QTimer::timeout, this, [this]() {
            saveAllDirty();
            saveSessionState();
        });

        // Header callbacks
        headerBar_->onTabSelected = [this](int index) {
            setCurrentTabIndex(index);
        };
        headerBar_->onTabClosed = [this](int index) {
            closeTab(index);
        };
        headerBar_->onTabRenamed = [this](int index, const QString &newName) {
            renameTab(index, newName);
        };
        headerBar_->onNewTabRequested = [this]() {
            createNewTab();
        };

        searchOverlay_ = new QuickSearchOverlay(appConfig_.theme, centralRoot_);
        searchOverlay_->onFileSelected = [this](const QString &filePath) {
            openFileByPath(filePath);
        };
        searchOverlay_->onDismissed = [this]() {
            if (auto *ed = currentEditor()) {
                ed->setFocus();
            }
        };

        findReplaceBar_ = new FindReplaceBar(appConfig_.theme, centralRoot_);
        findReplaceBar_->onQueryChanged = [this](const QString &needle, int activeIdx) -> int {
            if (auto *ed = currentEditor()) {
                return ed->updateSearchHighlights(needle, activeIdx);
            }
            return 0;
        };
        findReplaceBar_->onReplaceAll = [this](const QString &needle, const QString &replacement) -> int {
            if (auto *ed = currentEditor()) {
                int replaced = ed->replaceAllOccurrences(needle, replacement);
                if (replaced > 0) {
                    setDirty(ed, true);
                    autoSaveTimer_->start();
                }
                return replaced;
            }
            return 0;
        };
        findReplaceBar_->onDismissed = [this]() {
            if (auto *ed = currentEditor()) {
                ed->clearSearchHighlights();
                ed->setFocus();
            }
        };

        setupShortcuts();
        loadSession();
        setupConfigWatcher();
#ifdef Q_OS_ANDROID
        if (auto *im = QGuiApplication::inputMethod()) {
            connect(im, &QInputMethod::keyboardRectangleChanged, this, [this]() {
                update(rect());
                if (auto *ed = currentEditor()) {
                    ed->forceFullUpdate();
                }
            });
        }
#endif
    }

    QWidget *controlFocusTarget() const {
        if (searchOverlay_) {
            if (auto *inp = searchOverlay_->activeSearchInput()) {
                return inp;
            }
        }
        if (findReplaceBar_) {
            if (auto *inp = findReplaceBar_->activeInput()) {
                return inp;
            }
        }
        if (headerBar_) {
            if (auto *ren = headerBar_->activeInlineEditor()) {
                return ren;
            }
        }
        return currentEditor();
    }

    void setThemeByName(const QString &themeName) {
        themeOverride_ = themeName.trimmed();
        reloadConfigAndTheme();
    }

    static int parseControlKey(const QString &keyName, const QString &text) {
        if (keyName.compare(QLatin1String("Return"), Qt::CaseInsensitive) == 0) return Qt::Key_Return;
        if (keyName.compare(QLatin1String("Enter"), Qt::CaseInsensitive) == 0) return Qt::Key_Enter;
        if (keyName.compare(QLatin1String("Backspace"), Qt::CaseInsensitive) == 0) return Qt::Key_Backspace;
        if (keyName.compare(QLatin1String("Delete"), Qt::CaseInsensitive) == 0) return Qt::Key_Delete;
        if (keyName.compare(QLatin1String("Escape"), Qt::CaseInsensitive) == 0) return Qt::Key_Escape;
        if (keyName.compare(QLatin1String("Tab"), Qt::CaseInsensitive) == 0) return Qt::Key_Tab;
        if (keyName.compare(QLatin1String("Backtab"), Qt::CaseInsensitive) == 0) return Qt::Key_Backtab;
        if (keyName.compare(QLatin1String("Space"), Qt::CaseInsensitive) == 0) return Qt::Key_Space;
        if (keyName.compare(QLatin1String("Up"), Qt::CaseInsensitive) == 0) return Qt::Key_Up;
        if (keyName.compare(QLatin1String("Down"), Qt::CaseInsensitive) == 0) return Qt::Key_Down;
        if (keyName.compare(QLatin1String("Left"), Qt::CaseInsensitive) == 0) return Qt::Key_Left;
        if (keyName.compare(QLatin1String("Right"), Qt::CaseInsensitive) == 0) return Qt::Key_Right;
        if (keyName.compare(QLatin1String("Home"), Qt::CaseInsensitive) == 0) return Qt::Key_Home;
        if (keyName.compare(QLatin1String("End"), Qt::CaseInsensitive) == 0) return Qt::Key_End;
        if (keyName.compare(QLatin1String("PageUp"), Qt::CaseInsensitive) == 0) return Qt::Key_PageUp;
        if (keyName.compare(QLatin1String("PageDown"), Qt::CaseInsensitive) == 0) return Qt::Key_PageDown;
        if (keyName.compare(QLatin1String("F2"), Qt::CaseInsensitive) == 0) return Qt::Key_F2;
        if (keyName.size() == 1) {
            ushort uc = keyName.at(0).toUpper().unicode();
            if (uc >= 0x20 && uc <= 0x7E) return static_cast<int>(uc);
        }
        if (text.size() == 1) {
            ushort uc = text.at(0).toUpper().unicode();
            if (uc >= 0x20 && uc <= 0x7E) return static_cast<int>(uc);
        }
        return Qt::Key_unknown;
    }

    bool handleControlKey(const QJsonObject &obj) {
        QString keyName = obj.value(QStringLiteral("key")).toString();
        QString text = obj.value(QStringLiteral("text")).toString();
        Qt::KeyboardModifiers mods = Qt::NoModifier;
        const QJsonArray modArr = obj.value(QStringLiteral("modifiers")).toArray();
        for (const QJsonValue &v : modArr) {
            QString m = v.toString();
            if (m.compare(QLatin1String("Ctrl"), Qt::CaseInsensitive) == 0) mods |= Qt::ControlModifier;
            else if (m.compare(QLatin1String("Shift"), Qt::CaseInsensitive) == 0) mods |= Qt::ShiftModifier;
            else if (m.compare(QLatin1String("Alt"), Qt::CaseInsensitive) == 0) mods |= Qt::AltModifier;
            else if (m.compare(QLatin1String("Meta"), Qt::CaseInsensitive) == 0) mods |= Qt::MetaModifier;
        }

        int qtKey = parseControlKey(keyName, text);
        if (text.isEmpty() && qtKey == Qt::Key_Space && mods == Qt::NoModifier) {
            text = QStringLiteral(" ");
        }

        // Match window-level QShortcuts (e.g. Ctrl+W, Ctrl+Shift+T, Ctrl+0, Ctrl+F, F2)
        if ((mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) || qtKey == Qt::Key_F2) {
            QKeySequence seq(QKeyCombination(mods, static_cast<Qt::Key>(qtKey)));
            for (const auto &entry : shortcuts_) {
                if (entry.first && entry.first->isEnabled() && entry.first->key() == seq) {
                    if (entry.second) {
                        entry.second();
                    }
                    return true;
                }
            }
        }

        QWidget *target = controlFocusTarget();
        if (!target) return false;
        if (!target->hasFocus()) {
            target->setFocus(Qt::ActiveWindowFocusReason);
        }

        QKeyEvent press(QEvent::KeyPress, qtKey, mods, text);
        QCoreApplication::sendEvent(target, &press);
        QKeyEvent release(QEvent::KeyRelease, qtKey, mods, text);
        QCoreApplication::sendEvent(target, &release);
        return true;
    }

    QJsonObject handleControlCommand(const QJsonObject &obj, QByteArray &binaryPayload) {
        QString cmd = obj.value(QStringLiteral("cmd")).toString();
        QJsonObject resp;
        resp[QStringLiteral("ok")] = true;

        if (cmd == QLatin1String("ping")) {
            resp[QStringLiteral("w")] = width();
            resp[QStringLiteral("h")] = height();
            resp[QStringLiteral("theme")] = appConfig_.theme.name;
            resp[QStringLiteral("tabs")] = tabCount();
            return resp;
        }
        if (cmd == QLatin1String("key")) {
            resp[QStringLiteral("ok")] = handleControlKey(obj);
            return resp;
        }
        if (cmd == QLatin1String("ime")) {
            QWidget *target = controlFocusTarget();
            if (!target) {
                resp[QStringLiteral("ok")] = false;
                return resp;
            }
            if (!target->hasFocus()) {
                target->setFocus(Qt::ActiveWindowFocusReason);
            }
            QString preedit = obj.value(QStringLiteral("preedit")).toString();
            QString commit = obj.value(QStringLiteral("commit")).toString();
            int repStart = obj.value(QStringLiteral("replace_start")).toInt(0);
            int repLen = obj.value(QStringLiteral("replace_len")).toInt(0);
            QInputMethodEvent imeEv(preedit, {});
            if (!commit.isEmpty() || repLen > 0) {
                imeEv.setCommitString(commit, repStart, repLen);
            }
            QCoreApplication::sendEvent(target, &imeEv);
            return resp;
        }
        if (cmd == QLatin1String("set_theme")) {
            setThemeByName(obj.value(QStringLiteral("name")).toString());
            resp[QStringLiteral("theme")] = appConfig_.theme.name;
            return resp;
        }
        if (cmd == QLatin1String("click_task")) {
            bool toggled = false;
            if (auto *ed = currentEditor()) {
                toggled = ed->toggleTaskByMatch(
                    obj.value(QStringLiteral("text")).toString(),
                    obj.value(QStringLiteral("index")).toInt(0));
            }
            resp[QStringLiteral("ok")] = toggled;
            return resp;
        }
        if (cmd == QLatin1String("click_color")) {
            int idx = obj.value(QStringLiteral("index")).toInt(0);
            if (idx >= 0 && idx < 4) {
                applyColorSlotToCurrentEditor(idx);
            } else {
                resp[QStringLiteral("ok")] = false;
            }
            return resp;
        }
        if (cmd == QLatin1String("click_format")) {
            int idx = obj.value(QStringLiteral("index")).toInt(0);
            if (idx >= 0 && idx < 4 && formatButtons_[idx] && formatButtons_[idx]->onClicked) {
                formatButtons_[idx]->onClicked();
            } else {
                resp[QStringLiteral("ok")] = false;
            }
            return resp;
        }
        if (cmd == QLatin1String("scroll_top")) {
            if (auto *ed = currentEditor()) {
                if (auto *sb = ed->verticalScrollBar()) {
                    sb->setValue(sb->minimum());
                }
            }
            return resp;
        }
        if (cmd == QLatin1String("grab")) {
            QPixmap pm = grab();
            QImage img = pm.toImage().convertToFormat(QImage::Format_RGBA8888);
            const int rowBytes = img.width() * 4;
            binaryPayload.resize(rowBytes * img.height());
            for (int y = 0; y < img.height(); ++y) {
                std::memcpy(binaryPayload.data() + static_cast<size_t>(y) * rowBytes,
                            img.constScanLine(y),
                            static_cast<size_t>(rowBytes));
            }
            resp[QStringLiteral("w")] = img.width();
            resp[QStringLiteral("h")] = img.height();
            resp[QStringLiteral("bytes")] = binaryPayload.size();
            return resp;
        }
        if (cmd == QLatin1String("quit")) {
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            return resp;
        }

        resp[QStringLiteral("ok")] = false;
        resp[QStringLiteral("error")] = QStringLiteral("unknown command: ") + cmd;
        return resp;
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QMainWindow::resizeEvent(event);
        if (searchOverlay_) {
            searchOverlay_->syncGeometry();
        }
        if (findReplaceBar_) {
            findReplaceBar_->syncGeometry();
        }
    }

    void closeEvent(QCloseEvent *event) override {
        saveAllDirty();
        saveSessionState();
        QMainWindow::closeEvent(event);
    }

    bool event(QEvent *e) override {
#ifdef Q_OS_ANDROID
        if (e->type() == QEvent::UpdateRequest && isVisible()) {
            // Work around Qt 6.8 Android QBackingStore high-DPI partial-flush offset bug:
            // partial dirty rects with non-zero (x, y) get shifted by devicePixelRatio,
            // clipping the top/left of the editor and skipping lower lines. Expanding
            // every flush to the full top-level window starting at (0, 0) ensures the
            // entire surface is flushed cleanly on every keystroke, IME edit, and blink.
            update(rect());
            if (auto *ed = currentEditor()) {
                ed->forceFullUpdate();
            }
            if (searchOverlay_ && searchOverlay_->isVisible()) {
                searchOverlay_->update();
            }
        }
#endif
        if (e->type() == QEvent::WindowDeactivate) {
            saveAllDirty();
            saveSessionState();
        }
        return QMainWindow::event(e);
    }

private:
    void ensureDirectories() {
        QDir dir(notesDir_);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
    }

    QString sessionFilePath() const {
        return QDir(notesDir_).filePath(".session.json");
    }

    QString trashDirPath() const {
        return QDir(notesDir_).filePath(".trash");
    }

    void rebuildEditorFont() {
        editorFont_ = makeFontWithFallback(
            appConfig_.theme.editorFontFamily,
            fontPixelSize_,
            appConfig_.theme.editorFontWeight);
    }

    void applyWindowThemeStyle() {
        if (centralRoot_) {
            centralRoot_->setStyleSheet(
                QString("QWidget#centralRoot { background-color: %1; }")
                    .arg(appConfig_.theme.background.name(QColor::HexRgb)));
        }
        if (headerBar_) {
            headerBar_->applyTheme(appConfig_.theme);
        }
        if (searchOverlay_) {
            searchOverlay_->applyTheme(appConfig_.theme);
        }
        if (findReplaceBar_) {
            findReplaceBar_->applyTheme(appConfig_.theme);
        }
        for (int i = 0; i < 4; ++i) {
            if (colorButtons_[i]) {
                colorButtons_[i]->setColors(appConfig_.theme.textColors[i], appConfig_.theme.background);
            }
            if (formatButtons_[i]) {
                formatButtons_[i]->applyTheme(appConfig_.theme);
            }
        }
        if (mobileHighlightBtn_) {
            mobileHighlightBtn_->applyTheme(appConfig_.theme);
        }
        if (mobileSearchBtn_) {
            mobileSearchBtn_->applyTheme(appConfig_.theme);
        }
    }

    void syncFormatButtonsState() {
        NoteEditor *ed = currentEditor();
        if (formatButtons_[0]) {
            formatButtons_[0]->setActive(ed && ed->isBoldActive());
        }
        if (formatButtons_[1]) {
            formatButtons_[1]->setActive(ed && ed->isItalicActive());
        }
        if (formatButtons_[2]) {
            formatButtons_[2]->setActive(ed && ed->isBulletActive());
        }
        if (formatButtons_[3]) {
            formatButtons_[3]->setActive(ed && ed->isCheckboxActive());
        }
        bool hl = ed && ed->isHighlightMode();
        if (mobileHighlightBtn_) {
            mobileHighlightBtn_->setActive(hl);
        }
        int activeSlot = ed ? ed->activeTypingColorIndex() : 0;
        for (int i = 0; i < 4; ++i) {
            if (colorButtons_[i]) {
                colorButtons_[i]->setSquareMode(hl);
                colorButtons_[i]->setActiveSwatch(i == activeSlot);
            }
        }
    }

    void setupConfigWatcher() {
        configWatcher_ = new QFileSystemWatcher(this);
        updateWatchedConfigPaths();

        connect(configWatcher_, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
            QTimer::singleShot(100, this, [this]() {
                reloadConfigAndTheme();
            });
        });
    }

    void updateWatchedConfigPaths() {
        if (!configWatcher_) return;
        QStringList current = configWatcher_->files();
        if (!current.isEmpty()) {
            configWatcher_->removePaths(current);
        }
        if (!appConfig_.configFilePath.isEmpty() &&
            !appConfig_.configFilePath.startsWith(QLatin1String(":/")) &&
            QFileInfo::exists(appConfig_.configFilePath)) {
            configWatcher_->addPath(appConfig_.configFilePath);
        }
        if (!appConfig_.themeFilePath.isEmpty() &&
            !appConfig_.themeFilePath.startsWith(QLatin1String(":/")) &&
            QFileInfo::exists(appConfig_.themeFilePath)) {
            configWatcher_->addPath(appConfig_.themeFilePath);
        }
    }

    void reloadConfigAndTheme() {
        AppConfig updated = loadAppConfig(explicitConfigPath_, themeOverride_);
        appConfig_ = updated;
        fontPixelSize_ = appConfig_.theme.editorFontSize;
        rebuildEditorFont();
        applyWindowThemeStyle();
        setupShortcuts();

        for (int i = 0; i < tabCount(); ++i) {
            if (auto *ed = editorAt(i)) {
                ed->setFont(editorFont_);
                QFontMetrics fm(editorFont_);
                ed->setTabStopDistance(fm.horizontalAdvance(' ') * 4);
                ed->updateConfig(appConfig_.theme, appConfig_.keys);
            }
        }
        syncFormatButtonsState();
        updateWatchedConfigPaths();
        saveSessionState();
    }

    void setColorDotsHighlighted(bool active) {
        for (ColorDotButton *btn : colorButtons_) {
            if (btn) {
                btn->setColorModeHighlight(active);
            }
        }
    }

    void setFormatIconsHighlighted(bool active) {
        for (FormatIconButton *btn : formatButtons_) {
            if (btn) {
                btn->setFormatModeHighlight(active);
            }
        }
    }

    void applyColorSlotToCurrentEditor(int slotIndex) {
        if (auto *ed = currentEditor()) {
            ed->setActiveTypingColorSlot(slotIndex, true);
            setDirty(ed, true);
            autoSaveTimer_->start();
            ed->setFocus();
        }
    }

    void setupShortcuts() {
        for (const auto &entry : shortcuts_) {
            delete entry.first;
        }
        shortcuts_.clear();

        auto bind = [this](const QString &seqStr, std::function<void()> fn) {
            QString trimmed = seqStr.trimmed();
            if (trimmed.isEmpty()) return;
            // Skip leader-chord bindings like "jj+t" / "jj+[" which are handled in NoteEditor
            if ((!appConfig_.keys.newTabTrigger.isEmpty() &&
                 trimmed.startsWith(appConfig_.keys.newTabTrigger + QLatin1String("+"), Qt::CaseInsensitive)) ||
                (!appConfig_.keys.leaderTrigger.isEmpty() &&
                 trimmed.startsWith(appConfig_.keys.leaderTrigger + QLatin1String("+"), Qt::CaseInsensitive))) {
                return;
            }
            auto *sc = new QShortcut(QKeySequence(trimmed), this);
            connect(sc, &QShortcut::activated, this, fn);
            shortcuts_.append({sc, std::move(fn)});
        };

        const KeybindingsConfig &kb = appConfig_.keys;
        bind(kb.newTab, [this]() { createNewTab(); });
        bind(kb.newTabAlt, [this]() { createNewTab(); });
        bind(kb.closeTab, [this]() {
            if (tabCount() > 0) {
                closeTab(currentTabIndex());
            }
        });
        bind(kb.reopenClosedTab, [this]() { reopenClosedTab(); });
        bind(kb.save, [this]() {
            saveAllDirty();
            saveSessionState();
        });
        bind(kb.renameTab, [this]() {
            int idx = currentTabIndex();
            if (idx >= 0) {
                headerBar_->startRename(idx);
            }
        });
        bind(kb.renameTabAlt, [this]() {
            int idx = currentTabIndex();
            if (idx >= 0) {
                headerBar_->startRename(idx);
            }
        });

        bind(kb.nextTab, [this]() { cycleTab(1); });
        bind(kb.nextTabAlt, [this]() { cycleTab(1); });
        bind(kb.prevTab, [this]() { cycleTab(-1); });
        bind(kb.prevTabAlt, [this]() { cycleTab(-1); });

        for (int i = 1; i <= 9; ++i) {
            bind(QString("Alt+%1").arg(i), [this, i]() {
                int target = (i == 9) ? (tabCount() - 1) : (i - 1);
                if (target >= 0 && target < tabCount()) {
                    setCurrentTabIndex(target);
                }
            });
        }

        bind(kb.zoomIn, [this]() {
            if (auto *ed = currentEditor()) {
                ed->adjustTypingFontSize(appConfig_.keys.fontSizeStep);
            }
        });
        bind(kb.zoomOut, [this]() {
            if (auto *ed = currentEditor()) {
                ed->adjustTypingFontSize(-appConfig_.keys.fontSizeStep);
            }
        });
        bind(kb.zoomReset, [this]() {
            if (auto *ed = currentEditor()) {
                ed->resetHeadingTier();
            }
        });
        bind(kb.findReplaceAlt, [this]() {
            openFindReplaceBar();
        });
    }

    int tabCount() const {
        return editorStack_->count();
    }

    int currentTabIndex() const {
        return editorStack_->currentIndex();
    }

    void setCurrentTabIndex(int index) {
        if (index < 0 || index >= tabCount()) {
            return;
        }
        if (findReplaceBar_ && findReplaceBar_->isVisible()) {
            findReplaceBar_->dismiss();
        }
        saveAllDirty();
        setColorDotsHighlighted(false);
        setFormatIconsHighlighted(false);
        editorStack_->setCurrentIndex(index);
        headerBar_->setCurrentIndex(index);
        syncFormatButtonsState();
        if (!loadingSession_) {
            saveSessionState();
        }
        if (auto *ed = editorAt(index)) {
            ed->setFocus();
        }
    }

    void syncHeaderTabs() {
        QStringList titles;
        for (int i = 0; i < tabCount(); ++i) {
            titles.append(extractDisplayTitle(filePathAt(i)));
        }
        headerBar_->setTabs(titles, currentTabIndex());
    }

    void cycleTab(int delta) {
        int count = tabCount();
        if (count <= 1) {
            return;
        }
        int next = (currentTabIndex() + delta + count) % count;
        setCurrentTabIndex(next);
    }

    NoteEditor *editorAt(int index) const {
        return dynamic_cast<NoteEditor *>(editorStack_->widget(index));
    }

    NoteEditor *currentEditor() const {
        return editorAt(currentTabIndex());
    }

    QString filePathAt(int index) const {
        if (auto *ed = editorAt(index)) {
            return ed->property("noteFilePath").toString();
        }
        return {};
    }

    void setFilePathAt(int index, const QString &path) {
        if (auto *ed = editorAt(index)) {
            ed->setProperty("noteFilePath", path);
        }
    }

    bool isDirty(NoteEditor *ed) const {
        return ed && ed->property("noteDirty").toBool();
    }

    void setDirty(NoteEditor *ed, bool dirty) {
        if (ed) {
            ed->setProperty("noteDirty", dirty);
        }
    }

    QString uniqueNoteFilePath(const QString &desiredBaseName,
                               const QString &ignoreFilePath = {},
                               const QString &timestampPrefix = {}) const {
        QString base = sanitizeTitle(desiredBaseName);
        if (base.isEmpty()) {
            base = "Note";
        }
        QString prefix = timestampPrefix.isEmpty() ? makeTimestampPrefix() : timestampPrefix;
        QString ext = (!ignoreFilePath.isEmpty() && ignoreFilePath.endsWith(QLatin1String(".txt"), Qt::CaseInsensitive))
                          ? QStringLiteral(".txt")
                          : QStringLiteral(".md");

        QDir dir(notesDir_);
        QString candidate = dir.filePath(prefix + base + ext);
        if (candidate == ignoreFilePath || !QFileInfo::exists(candidate)) {
            return candidate;
        }

        int suffix = 2;
        while (true) {
            candidate = dir.filePath(QString("%1%2 %3%4").arg(prefix, base).arg(suffix).arg(ext));
            if (candidate == ignoreFilePath || !QFileInfo::exists(candidate)) {
                return candidate;
            }
            ++suffix;
        }
    }

    QString nextDefaultNoteFilePath() const {
        QStringList openTitles;
        for (int i = 0; i < tabCount(); ++i) {
            openTitles.append(extractDisplayTitle(filePathAt(i)));
        }

        int n = 1;
        QString title;
        while (true) {
            title = QString("Note %1").arg(n);
            if (!openTitles.contains(title, Qt::CaseInsensitive)) {
                break;
            }
            ++n;
        }
        return uniqueNoteFilePath(title);
    }

    int addTabForFile(const QString &filePath,
                      const QString &initialContent,
                      bool writeImmediately,
                      int insertAt = -1,
                      const QJsonArray &styleSpans = {},
                      int activeColorSlot = 0,
                      const QColor &activeColorFallback = {},
                      bool activeBold = false,
                      bool activeItalic = false,
                      int activeFontSize = -1,
                      bool highlightMode = false,
                      bool showLineNumbers = false) {
        auto *editor = new NoteEditor(appConfig_.theme, appConfig_.keys, editorStack_);
        editor->setFont(editorFont_);
        QFontMetrics fm(editorFont_);
        editor->setTabStopDistance(fm.horizontalAdvance(' ') * 4);
        bool useMarkdown = isMarkdownFile(filePath) || styleSpans.isEmpty();
        if (useMarkdown) {
            editor->importMarkdown(initialContent);
        } else {
            editor->setPlainText(initialContent);
            editor->importStyleSpans(styleSpans);
        }
        int initSize = useMarkdown
                           ? editor->activeFontSize()
                           : ((activeFontSize > 0) ? activeFontSize : appConfig_.theme.editorFontSize);
        editor->setFormattingState(activeBold, activeItalic, initSize, highlightMode);
        editor->setLineNumbersVisible(showLineNumbers, false);

        if (activeColorSlot >= 0 && activeColorSlot < 4) {
            editor->setActiveTypingColorSlot(activeColorSlot, false);
        } else if (activeColorFallback.isValid()) {
            editor->setActiveTypingColor(activeColorFallback, false);
        } else {
            editor->setActiveTypingColorSlot(0, false);
        }
        editor->setProperty("noteFilePath", filePath);
        editor->setProperty("noteMarkdownMode", useMarkdown);
        editor->setProperty("noteDirty", writeImmediately);

        editor->onLeaderModeChanged = [this](bool active) {
            setColorDotsHighlighted(active);
            setFormatIconsHighlighted(active);
        };
        editor->onLineNumbersChanged = [this](bool) {
            saveSessionState();
        };
        editor->onFormattingChanged = [this, editor]() {
            syncFormatButtonsState();
            setDirty(editor, true);
            autoSaveTimer_->start();
        };
        editor->onToolbarSyncNeeded = [this]() {
            syncFormatButtonsState();
        };
        editor->onNewTabTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                createNewTab();
            });
        };
        editor->onPrevTabTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                cycleTab(-1);
            });
        };
        editor->onNextTabTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                cycleTab(1);
            });
        };
        editor->onRenameTabTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                int idx = currentTabIndex();
                if (idx >= 0) {
                    headerBar_->startRename(idx);
                }
            });
        };
        editor->onSearchTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                openSearchOverlay();
            });
        };
        editor->onFindReplaceTriggered = [this]() {
            QTimer::singleShot(0, this, [this]() {
                openFindReplaceBar();
            });
        };

        int idx = (insertAt >= 0 && insertAt <= tabCount())
                      ? editorStack_->insertWidget(insertAt, editor)
                      : editorStack_->addWidget(editor);

        syncHeaderTabs();

        if (writeImmediately) {
            saveEditor(editor);
        }

        connect(editor, &QTextEdit::textChanged, this, [this, editor]() {
            setDirty(editor, true);
            autoSaveTimer_->start();
        });

        return idx;
    }

    void openSearchOverlay() {
        if (findReplaceBar_ && findReplaceBar_->isVisible()) {
            findReplaceBar_->dismiss();
        }
        saveAllDirty();
        if (searchOverlay_) {
            searchOverlay_->openForDirectory(notesDir_);
        }
    }

    void openFindReplaceBar() {
        if (searchOverlay_ && searchOverlay_->isVisible()) {
            searchOverlay_->dismiss();
        }
        if (findReplaceBar_) {
            findReplaceBar_->openBar();
        }
    }

    void openFileByPath(const QString &filePath) {
        QString targetClean = QDir::cleanPath(filePath);
        for (int i = 0; i < tabCount(); ++i) {
            if (QDir::cleanPath(filePathAt(i)) == targetClean) {
                setCurrentTabIndex(i);
                return;
            }
        }
        if (QFileInfo::exists(targetClean)) {
            QString fname = QFileInfo(targetClean).fileName();
            QString content = readFileContent(targetClean);
            QJsonArray spans = savedSpansMap_[fname].toArray();
            int slot = savedActiveSlotsMap_.contains(fname) ? savedActiveSlotsMap_[fname].toInt(0) : -1;
            QColor activeCol(savedActiveColorsMap_[fname].toString());
            QJsonObject fObj = savedActiveFormatsMap_[fname].toObject();
            bool b = fObj["bold"].toBool(false);
            bool itl = fObj["italic"].toBool(false);
            int sz = fObj["size"].toInt(appConfig_.theme.editorFontSize);
            bool hl = fObj["highlight"].toBool(false);
            bool ln = fObj["line_numbers"].toBool(false);

            int idx = addTabForFile(targetClean, content, false, -1, spans, slot, activeCol, b, itl, sz, hl, ln);
            setCurrentTabIndex(idx);
            saveSessionState();
        }
    }

    void createNewTab() {
        QString path = nextDefaultNoteFilePath();
        int idx = addTabForFile(path, QString(), true);
        setCurrentTabIndex(idx);
        saveSessionState();
    }

    void renameTab(int index, const QString &requestedName) {
        if (index < 0 || index >= tabCount()) {
            return;
        }
        saveAllDirty();

        QString clean = sanitizeTitle(requestedName);
        if (clean.isEmpty()) {
            return;
        }

        QString oldPath = filePathAt(index);
        QString oldTitle = extractDisplayTitle(oldPath);
        if (clean == oldTitle) {
            return;
        }

        QString existingPrefix = extractTimestampPrefix(oldPath);
        QString newPath = uniqueNoteFilePath(clean, oldPath, existingPrefix);
        if (QFile::exists(oldPath)) {
            if (!QFile::rename(oldPath, newPath)) {
                return;
            }
        } else {
            setFilePathAt(index, newPath);
            saveEditor(editorAt(index));
        }

        QString oldFname = QFileInfo(oldPath).fileName();
        QString newFname = QFileInfo(newPath).fileName();
        if (oldFname != newFname) {
            if (savedSpansMap_.contains(oldFname)) {
                savedSpansMap_[newFname] = savedSpansMap_.take(oldFname);
            }
            if (savedActiveColorsMap_.contains(oldFname)) {
                savedActiveColorsMap_[newFname] = savedActiveColorsMap_.take(oldFname);
            }
            if (savedActiveSlotsMap_.contains(oldFname)) {
                savedActiveSlotsMap_[newFname] = savedActiveSlotsMap_.take(oldFname);
            }
            if (savedActiveFormatsMap_.contains(oldFname)) {
                savedActiveFormatsMap_[newFname] = savedActiveFormatsMap_.take(oldFname);
            }
        }

        setFilePathAt(index, newPath);
        syncHeaderTabs();
        saveSessionState();

        if (auto *ed = editorAt(index)) {
            ed->setFocus();
        }
    }

    void closeTab(int index) {
        if (index < 0 || index >= tabCount()) {
            return;
        }

        NoteEditor *ed = editorAt(index);
        saveEditor(ed);

        QString path = filePathAt(index);
        QString fname = QFileInfo(path).fileName();
        QString title = QFileInfo(path).completeBaseName();

        // Never delete or move files from the filesystem when closing a tab;
        // preserve formatting metadata so reopening via // or Ctrl+Shift+T restores everything.
        if (ed && !fname.isEmpty()) {
            QJsonArray spans = isMarkdownFile(path) ? QJsonArray{} : ed->exportStyleSpans();
            QString activeCol = ed->activeTypingColor().name(QColor::HexRgb).toUpper();
            int activeSlot = ed->activeTypingColorIndex();
            bool b = ed->isBoldActive();
            bool itl = ed->isItalicActive();
            int sz = ed->activeFontSize();
            bool hl = ed->isHighlightMode();
            bool ln = ed->isLineNumbersVisible();

            if (isMarkdownFile(path)) {
                savedSpansMap_.remove(fname);
            } else {
                savedSpansMap_[fname] = spans;
            }
            savedActiveColorsMap_[fname] = activeCol;
            savedActiveSlotsMap_[fname] = activeSlot;
            QJsonObject fObj;
            fObj["bold"] = b;
            fObj["italic"] = itl;
            fObj["size"] = sz;
            fObj["highlight"] = hl;
            fObj["line_numbers"] = ln;
            savedActiveFormatsMap_[fname] = fObj;

            closedStack_.push(ClosedNote{
                title,
                path,
                spans,
                activeCol,
                activeSlot,
                b,
                itl,
                sz,
                hl,
                ln,
                index});
        }

        QWidget *w = editorStack_->widget(index);
        editorStack_->removeWidget(w);
        delete w;

        if (tabCount() == 0) {
            createNewTab();
        } else {
            syncHeaderTabs();
            syncFormatButtonsState();
            saveSessionState();
        }
    }

    void reopenClosedTab() {
        while (!closedStack_.isEmpty()) {
            ClosedNote item = closedStack_.pop();
            QString restoredPath = QDir::cleanPath(item.trashFilePath);
            if (!QFileInfo::exists(restoredPath)) {
                continue;
            }
            // If already open in a tab, just switch to it
            for (int i = 0; i < tabCount(); ++i) {
                if (QDir::cleanPath(filePathAt(i)) == restoredPath) {
                    setCurrentTabIndex(i);
                    return;
                }
            }
            QString content = readFileContent(restoredPath);
            int targetIdx = std::clamp(item.index, 0, tabCount());
            int idx = addTabForFile(
                restoredPath,
                content,
                false,
                targetIdx,
                item.styleSpans,
                item.activeColorIndex,
                QColor(item.activeColor),
                item.activeBold,
                item.activeItalic,
                item.activeFontSize,
                item.highlightMode,
                item.showLineNumbers);
            setCurrentTabIndex(idx);
            saveSessionState();
            return;
        }
    }

    static QString readFileContent(const QString &path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return {};
        }
        QTextStream in(&file);
        return in.readAll();
    }

    void saveEditor(NoteEditor *ed) {
        if (!ed || !isDirty(ed)) {
            return;
        }
        QString path = ed->property("noteFilePath").toString();
        if (path.isEmpty()) {
            return;
        }

        ensureDirectories();
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            if (isMarkdownFile(path) || ed->property("noteMarkdownMode").toBool()) {
                out << ed->exportMarkdown();
            } else {
                out << ed->toPlainText();
            }
            out.flush();
            if (file.commit()) {
                setDirty(ed, false);
            }
        }
    }

    void saveAllDirty() {
        if (autoSaveTimer_->isActive()) {
            autoSaveTimer_->stop();
        }
        for (int i = 0; i < tabCount(); ++i) {
            saveEditor(editorAt(i));
        }
    }

    void saveSessionState() {
        if (loadingSession_) {
            return;
        }
        ensureDirectories();

        QJsonArray tabsArray;
        for (int i = 0; i < tabCount(); ++i) {
            QString path = filePathAt(i);
            if (!path.isEmpty()) {
                QString fname = QFileInfo(path).fileName();
                tabsArray.append(fname);
                if (auto *ed = editorAt(i)) {
                    if (isMarkdownFile(path)) {
                        savedSpansMap_.remove(fname);
                    } else {
                        savedSpansMap_[fname] = ed->exportStyleSpans();
                    }
                    savedActiveColorsMap_[fname] = ed->activeTypingColor().name(QColor::HexRgb).toUpper();
                    savedActiveSlotsMap_[fname] = ed->activeTypingColorIndex();
                    QJsonObject fObj;
                    fObj["bold"] = ed->isBoldActive();
                    fObj["italic"] = ed->isItalicActive();
                    fObj["size"] = ed->activeFontSize();
                    fObj["highlight"] = ed->isHighlightMode();
                    fObj["line_numbers"] = ed->isLineNumbersVisible();
                    savedActiveFormatsMap_[fname] = fObj;
                }
            }
        }

        QJsonObject root;
        root["open_tabs"] = tabsArray;
        int currentIdx = currentTabIndex();
        if (currentIdx >= 0) {
            root["active_tab"] = QFileInfo(filePathAt(currentIdx)).fileName();
        }
        root["window_width"] = width();
        root["window_height"] = height();
        root["tab_color_spans"] = savedSpansMap_;
        root["tab_active_colors"] = savedActiveColorsMap_;
        root["tab_active_color_slots"] = savedActiveSlotsMap_;
        root["tab_active_formats"] = savedActiveFormatsMap_;

        QSaveFile file(sessionFilePath());
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
            file.commit();
        }
    }

    void loadSession() {
        loadingSession_ = true;

        QDir dir(notesDir_);
        QStringList existingFiles = dir.entryList(QStringList() << "*.md" << "*.txt", QDir::Files, QDir::Name);

        QStringList orderedFiles;
        QString activeFileName;
        bool hasSessionFile = false;

        QFile sessionFile(sessionFilePath());
        if (sessionFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QJsonDocument doc = QJsonDocument::fromJson(sessionFile.readAll());
            if (doc.isObject()) {
                hasSessionFile = true;
                QJsonObject obj = doc.object();
                int w = obj["window_width"].toInt(appConfig_.theme.windowWidth);
                int h = obj["window_height"].toInt(appConfig_.theme.windowHeight);
#ifndef Q_OS_ANDROID
                resize(std::max(300, w), std::max(240, h));
#else
                Q_UNUSED(w);
                Q_UNUSED(h);
#endif

                activeFileName = obj["active_tab"].toString();
                savedSpansMap_ = obj["tab_color_spans"].toObject();
                savedActiveColorsMap_ = obj["tab_active_colors"].toObject();
                savedActiveSlotsMap_ = obj["tab_active_color_slots"].toObject();
                savedActiveFormatsMap_ = obj["tab_active_formats"].toObject();

                QJsonArray arr = obj["open_tabs"].toArray();
                for (const QJsonValue &v : arr) {
                    QString fname = v.toString();
                    if (existingFiles.contains(fname) && !orderedFiles.contains(fname)) {
                        orderedFiles.append(fname);
                    }
                }
            }
        }

        // Only auto-open all existing .txt files on first launch when no .session.json exists
        if (!hasSessionFile) {
            for (const QString &fname : existingFiles) {
                if (!orderedFiles.contains(fname)) {
                    orderedFiles.append(fname);
                }
            }
        }

        int activeIndex = 0;
        for (const QString &fname : orderedFiles) {
            QString fullPath = dir.filePath(fname);
            QString content = readFileContent(fullPath);
            QJsonArray spans = savedSpansMap_[fname].toArray();
            int slot = savedActiveSlotsMap_.contains(fname) ? savedActiveSlotsMap_[fname].toInt(0) : -1;
            QColor activeCol(savedActiveColorsMap_[fname].toString());
            QJsonObject fObj = savedActiveFormatsMap_[fname].toObject();
            bool b = fObj["bold"].toBool(false);
            bool itl = fObj["italic"].toBool(false);
            int sz = fObj["size"].toInt(appConfig_.theme.editorFontSize);
            bool hl = fObj["highlight"].toBool(false);
            bool ln = fObj["line_numbers"].toBool(false);

            int idx = addTabForFile(fullPath, content, false, -1, spans, slot, activeCol, b, itl, sz, hl, ln);
            if (fname == activeFileName) {
                activeIndex = idx;
            }
        }

        if (tabCount() == 0) {
            QString initialPath = nextDefaultNoteFilePath();
            addTabForFile(initialPath, QString(), true);
            activeIndex = 0;
        }

        loadingSession_ = false;
        setCurrentTabIndex(activeIndex);
        syncHeaderTabs();
        syncFormatButtonsState();
        saveSessionState();
    }

    AppConfig appConfig_;
    QString explicitConfigPath_;
    QString themeOverride_;
    QString notesDir_;
    QWidget *centralRoot_ = nullptr;
    HeaderTabBar *headerBar_ = nullptr;
    QStackedWidget *editorStack_ = nullptr;
    QuickSearchOverlay *searchOverlay_ = nullptr;
    FindReplaceBar *findReplaceBar_ = nullptr;
    std::array<FormatIconButton *, 4> formatButtons_ = {nullptr, nullptr, nullptr, nullptr};
    FormatIconButton *mobileHighlightBtn_ = nullptr;
    FormatIconButton *mobileSearchBtn_ = nullptr;
    std::array<ColorDotButton *, 4> colorButtons_ = {nullptr, nullptr, nullptr, nullptr};
    QList<QPair<QShortcut *, std::function<void()>>> shortcuts_;
    QFileSystemWatcher *configWatcher_ = nullptr;
    QTimer *autoSaveTimer_ = nullptr;
    QFont editorFont_;
    int fontPixelSize_ = 16;
    bool loadingSession_ = false;
    QStack<ClosedNote> closedStack_;
    QJsonObject savedSpansMap_;
    QJsonObject savedActiveColorsMap_;
    QJsonObject savedActiveSlotsMap_;
    QJsonObject savedActiveFormatsMap_;
};

} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    QApplication::setApplicationName("mimenotes");
    QApplication::setApplicationDisplayName("Mime Notes");
    QApplication::setDesktopFileName("mimenotes");
    QApplication::setApplicationVersion("1.4.2");

    QIcon appIcon = QIcon::fromTheme("mimenotes");
    if (appIcon.isNull()) {
        QString localIcon = QDir(QCoreApplication::applicationDirPath()).filePath("mimenotes.svg");
        if (QFileInfo::exists(localIcon)) {
            appIcon = QIcon(localIcon);
        } else {
            QString userIcon = QDir::home().filePath(".local/share/icons/hicolor/scalable/apps/mimenotes.svg");
            if (QFileInfo::exists(userIcon)) {
                appIcon = QIcon(userIcon);
            } else if (QFile::exists(QStringLiteral(":/mimenotes.svg"))) {
                appIcon = QIcon(QStringLiteral(":/mimenotes.svg"));
            }
        }
    }
    if (!appIcon.isNull()) {
        app.setWindowIcon(appIcon);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("Mime Notes: Minimalist Markdown notepad with automatic saving.");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption dirOption(
        QStringList() << "d" << "dir",
        "Directory where note .md files are stored (default: Documents/Mimenotes).",
        "path");
    parser.addOption(dirOption);

    QCommandLineOption configOption(
        QStringList() << "c" << "config",
        "Path to config.json (default: ./config.json or OS user config directory).",
        "file");
    parser.addOption(configOption);

    QCommandLineOption themeOption(
        QStringList() << "t" << "theme",
        "Theme name from the themes/ folder (overrides 'theme' in config.json).",
        "name");
    parser.addOption(themeOption);

    QCommandLineOption screenshotOption(
        QStringList() << "screenshot",
        "Render window to a PNG file and exit (for visual verification).",
        "file");
    parser.addOption(screenshotOption);

    QCommandLineOption controlOption(
        QStringList() << "control",
        "Read newline-delimited JSON automation commands from stdin (for scripted demos/recording).");
    parser.addOption(controlOption);

    parser.addPositionalArgument("directory", "Optional notes directory path.", "[directory]");
    parser.process(app);

    QString explicitNotesDir = parser.value(dirOption);
    if (explicitNotesDir.isEmpty() && !parser.positionalArguments().isEmpty()) {
        explicitNotesDir = parser.positionalArguments().first();
    }
    if (explicitNotesDir.isEmpty()) {
        explicitNotesDir = qEnvironmentVariable("MIMENOTES_DIR");
    }
    if (explicitNotesDir.isEmpty()) {
        explicitNotesDir = qEnvironmentVariable("NOTES_DIR");
    }

    QString explicitConfigPath = parser.value(configOption);
    QString themeOverride = parser.value(themeOption);

    AppConfig appConfig = loadAppConfig(explicitConfigPath, themeOverride);

    NotepadWindow window(appConfig, explicitNotesDir, explicitConfigPath, themeOverride);
#ifdef Q_OS_ANDROID
    window.showMaximized();
#else
    window.show();
#endif

    QString screenshotPath = parser.value(screenshotOption);
    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(50, &app, [&window, screenshotPath, &app]() {
            window.grab().save(screenshotPath);
            app.quit();
        });
    }

    std::thread controlThread;
    if (parser.isSet(controlOption)) {
        window.activateWindow();
        if (QWidget *target = window.controlFocusTarget()) {
            target->setFocus(Qt::ActiveWindowFocusReason);
        }
        controlThread = std::thread([&window, &app]() {
            std::string line;
            while (std::getline(std::cin, line)) {
                if (line.empty()) continue;
                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(
                    QByteArray(line.data(), static_cast<int>(line.size())), &err);
                QJsonObject resp;
                QByteArray binaryPayload;
                if (err.error != QJsonParseError::NoError || !doc.isObject()) {
                    resp[QStringLiteral("ok")] = false;
                    resp[QStringLiteral("error")] = QStringLiteral("invalid json");
                } else {
                    QJsonObject cmdObj = doc.object();
                    bool invoked = QMetaObject::invokeMethod(
                        &window,
                        [&window, cmdObj, &resp, &binaryPayload]() {
                            resp = window.handleControlCommand(cmdObj, binaryPayload);
                        },
                        Qt::BlockingQueuedConnection);
                    if (!invoked) {
                        break;
                    }
                }
                QByteArray header = QJsonDocument(resp).toJson(QJsonDocument::Compact);
                header.append('\n');
                std::fwrite(header.constData(), 1, static_cast<size_t>(header.size()), stdout);
                if (!binaryPayload.isEmpty()) {
                    std::fwrite(binaryPayload.constData(), 1, static_cast<size_t>(binaryPayload.size()), stdout);
                }
                std::fflush(stdout);
                if (doc.isObject() && doc.object().value(QStringLiteral("cmd")).toString() == QLatin1String("quit")) {
                    break;
                }
            }
            QMetaObject::invokeMethod(&app, "quit", Qt::QueuedConnection);
        });
    }

    int rc = app.exec();
    if (controlThread.joinable()) {
        controlThread.detach();
    }
    return rc;
}
