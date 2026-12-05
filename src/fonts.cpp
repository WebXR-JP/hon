#include "document.h"
#include <QFontDatabase>
#include <QDebug>

static void initializeFontResources() { Q_INIT_RESOURCE(bundled_fonts); }

namespace Hon {
QStringList bundledFonts() {
    static const QStringList families=[] {
        initializeFontResources();
        QStringList result;
        for(const auto *file:{"NotoSansJP.ttf","NotoSerifJP.ttf","DelaGothicOne-Regular.ttf","Yomogi-Regular.ttf"}) {
            const int id=QFontDatabase::addApplicationFont(QString(":/fonts/")+file);
            if(id<0) qWarning("Could not load bundled font: %s",file);
            else result.append(QFontDatabase::applicationFontFamilies(id));
        }
        result.removeDuplicates();
        return result;
    }();
    return families;
}
}
