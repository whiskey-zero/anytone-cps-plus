// Headless codeplug validator.
//   validate-tool --self-test
//   validate-tool <codeplug.atd> [<codeplug.atd> ...]
#include <QCoreApplication>
#include <cstdio>

#include "codeplug_validator.h"

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if(argc < 2){
        std::fprintf(stderr, "usage: validate-tool --self-test | <codeplug.atd> [...]\n");
        return 2;
    }
    if(QString::fromLocal8Bit(argv[1]) == QString("--self-test")){
        QString failure;
        if(!CodeplugValidation::selfTest(&failure)){
            std::fprintf(stderr, "self-test: FAIL: %s\n", qPrintable(failure));
            return 1;
        }
        std::fprintf(stderr, "self-test: PASS\n");
        return 0;
    }

    int failed = 0;
    for(int i = 1; i < argc; ++i){
        const QString path = QString::fromLocal8Bit(argv[i]);
        const CodeplugValidation::Result result = CodeplugValidation::validateFile(path);
        std::fprintf(stderr, "=== %s ===\n%s\n", qPrintable(path),
                     qPrintable(CodeplugValidation::format(result)));
        if(!result.ok() || result.hasErrors()) failed = 1;
    }
    return failed;
}
