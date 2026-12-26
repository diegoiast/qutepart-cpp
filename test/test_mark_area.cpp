/*
 * Copyright (C) 2026-...  Diego Iastrubni <diegoiast@gmail.com>
 * SPDX-License-Identifier: MIT
 */

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QScrollBar>
#include <QTest>

#include "qutepart/qutepart.h"
#include "qutepart/theme.h"
#include "side_areas.h"

class Test : public QObject {
    Q_OBJECT

  private:
    static QWidget *markAreaOf(Qutepart::Qutepart &qpart) {
        for (auto area : qpart.findChildren<Qutepart::SideArea *>()) {
            if (auto markArea = dynamic_cast<Qutepart::MarkArea *>(area)) {
                return markArea;
            }
        }
        return nullptr;
    }

    static QPoint positionOfLine(Qutepart::Qutepart &qpart, int line) {
        auto cursor = QTextCursor(qpart.document()->findBlockByNumber(line));
        return QPoint(5, qpart.QPlainTextEdit::cursorRect(cursor).center().y());
    }

    /// Bottom one first. Do not use it for the current line, which has its own background.
    static QList<QColor> backgroundsOf(const Qutepart::Qutepart &qpart, int line) {
        auto colors = QList<QColor>();
        for (auto const &selection : qpart.extraSelections()) {
            if (selection.cursor.blockNumber() == line &&
                selection.format.boolProperty(QTextFormat::FullWidthSelection)) {
                colors.append(selection.format.background().color());
            }
        }
        return colors;
    }

    static bool loadTheme(Qutepart::Theme &theme, const QString &breakpointColor) {
        auto file = QFile(":/qutepart/themes/dracula.theme");
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        auto json = QJsonDocument::fromJson(file.readAll()).object();
        auto colors = json["editor-colors"].toObject();
        colors["MarkBreakpointActive"] = breakpointColor;
        json["editor-colors"] = colors;
        return theme.loadTheme(QJsonDocument(json));
    }

  private slots:
    void initTestCase() { Q_INIT_RESOURCE(qutepart_theme_data); }

    void breakpointHasBackground() {
        Qutepart::Theme theme;
        QVERIFY(loadTheme(theme, "#123456"));
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.setLineBreakpoint(1, true);
        QCOMPARE(backgroundsOf(qpart, 1).size(), 1);

        qpart.setTheme(&theme);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({QColor("#123456")}));
        qpart.setLineBreakpoint(1, true);
        QCOMPARE(backgroundsOf(qpart, 1).size(), 1);
        // Building a project does this
        qpart.removeMetaData();
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({QColor("#123456")}));
        qpart.setLineBreakpoint(1, false);
        QVERIFY(backgroundsOf(qpart, 1).isEmpty());
    }

    void transparentBreakpointHasNoBackground_data() {
        QTest::addColumn<QString>("color");
        QTest::newRow("name") << "transparent";
        QTest::newRow("alpha") << "#00ff5555";
    }

    void transparentBreakpointHasNoBackground() {
        QFETCH(QString, color);
        Qutepart::Theme theme;
        QVERIFY(loadTheme(theme, color));
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.setTheme(&theme);
        qpart.resize(400, 400);
        qpart.show();
        auto markArea = markAreaOf(qpart);
        auto const before = markArea->grab().toImage();
        qpart.setLineBreakpoint(1, true);
        QVERIFY(backgroundsOf(qpart, 1).isEmpty());
        qpart.setTheme(&theme);
        QVERIFY(backgroundsOf(qpart, 1).isEmpty());
        // The circle is still there
        QVERIFY(markArea->grab().toImage() != before);
    }

    void breakpointIsUnderOtherMarks() {
        // The color of an error in this theme
        auto const same = QColor("#ff5555");
        Qutepart::Theme theme;
        QVERIFY(loadTheme(theme, same.name()));
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.setTheme(&theme);
        auto const executing = qpart.getColorForLineFlag(Qutepart::EXECUTING_BIT);
        qpart.setLineExecuting(1, true);
        qpart.setLineBreakpoint(1, true);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({same, executing}));
        qpart.setTheme(&theme);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({same, executing}));
        qpart.setLineExecuting(1, false);

        qpart.setLineError(1, true);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({same, same}));
        qpart.setLineError(1, false);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({same}));
        qpart.setLineError(1, true);
        qpart.setLineBreakpoint(1, false);
        QCOMPARE(backgroundsOf(qpart, 1), QList<QColor>({same}));
    }

    void clickReportsTheLine() {
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.resize(400, 400);
        qpart.show();
        auto clicked = QList<int>();
        qpart.setMarkAreaCallback([&clicked](int line) { clicked.append(line); });

        auto markArea = markAreaOf(qpart);
        QVERIFY(markArea);
        QTest::mousePress(markArea, Qt::LeftButton, Qt::NoModifier, positionOfLine(qpart, 2));
        QTest::mousePress(markArea, Qt::LeftButton, Qt::NoModifier, positionOfLine(qpart, 0));
        QCOMPARE(clicked, QList<int>({2, 0}));

        // Other buttons, and the empty area after the last line
        QTest::mousePress(markArea, Qt::RightButton, Qt::NoModifier, positionOfLine(qpart, 1));
        QTest::mousePress(markArea, Qt::LeftButton, Qt::NoModifier, QPoint(5, 300));
        QCOMPARE(clicked.size(), 2);
    }

    void clickWhenScrolled() {
        Qutepart::Qutepart qpart(nullptr, QString("line\n").repeated(200));
        qpart.resize(400, 200);
        qpart.show();
        qpart.verticalScrollBar()->setValue(100);
        auto clicked = -1;
        qpart.setMarkAreaCallback([&clicked](int line) { clicked = line; });
        QTest::mousePress(markAreaOf(qpart), Qt::LeftButton, Qt::NoModifier,
                          positionOfLine(qpart, 103));
        QCOMPARE(clicked, 103);
    }

    void breakpointMovesWithTheText() {
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.setLineBreakpoint(1, true);
        auto cursor = QTextCursor(qpart.document());
        cursor.movePosition(QTextCursor::EndOfBlock);
        cursor.insertText("\nnew");
        QVERIFY(!qpart.getLineBreakpoint(1));
        QVERIFY(qpart.getLineBreakpoint(2));
    }

    void breakpointsAreNotMetaData() {
        Qutepart::Qutepart qpart(nullptr, "zero\none\ntwo");
        qpart.setLineBreakpoint(1, true);
        qpart.setLineError(1, true);
        qpart.removeMetaData();
        QVERIFY(qpart.getLineBreakpoint(1));
        QVERIFY(!qpart.getLineError(1));
    }
};

QTEST_MAIN(Test)
#include "test_mark_area.moc"
