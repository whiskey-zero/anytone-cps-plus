#include <QCoreApplication>
#include <QStringList>
#include <QTextStream>

#include "codeplug_diff.h"

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    const QStringList args = app.arguments();

    if (args.size() == 2 && args.at(1) == QStringLiteral("--self-test")) {
        QString failure;
        if (CodeplugDiff::selfTest(&failure)) {
            out << QStringLiteral("self-test: PASS\n");
            return 0;
        }
        out << QStringLiteral("self-test: FAIL\n") << failure << QStringLiteral("\n");
        return 1;
    }

    if (args.size() != 3) {
        out << QStringLiteral("usage: codeplug-diff --self-test | codeplug-diff old.atd new.atd\n")
            << QStringLiteral("exit codes: 0 identical, 1 differences, 2 usage, 3 error\n");
        return 2;
    }

    const CodeplugDiff::Result result = CodeplugDiff::diffFiles(args.at(1), args.at(2));
    out << CodeplugDiff::format(result) << QStringLiteral("\n");
    if (!result.ok()) {
        return 3;
    }
    return result.changes.isEmpty() ? 0 : 1;
}
