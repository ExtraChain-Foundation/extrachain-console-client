#include "console/consensus_documents.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QString>
#include <QStringList>

#include "adapters/qt/logging_adapter.h"

namespace {

    // The same choice of network as the seed addresses of the core
#if !defined(NDEBUG) || defined(EXTRACHAIN_TEST_NETWORK)
    const QString kBundle = QStringLiteral(":/consensus/test-network/");
#else
    const QString kBundle = QStringLiteral(":/consensus/main-network/");
#endif

    const QString kFolder   = QStringLiteral("consensus");
    const QString kAnchor   = QStringLiteral("trust-anchor.msgpack");
    const QString kIdentity = QStringLiteral("identity.msgpack");

    // The anchor goes last, so an interrupted install is repeated on the next start
    const QStringList kDocuments = {
        QStringLiteral("activation-manifest.msgpack"), QStringLiteral("governance-policy.msgpack"),
        QStringLiteral("recovery-policy.msgpack"),     QStringLiteral("shadow-config.msgpack"),
        QStringLiteral("validator-set.msgpack"),       kAnchor
    };

    QByteArray readAll(const QString& path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        return file.readAll();
    }

    bool writeAll(const QString& path, const QByteArray& content) {
        QSaveFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() && file.commit();
    }

} // namespace

namespace ConsensusDocuments {

    void installBundled() {
        const QByteArray anchor = readAll(kBundle + kAnchor);
        if (anchor.isEmpty()) {
            eLog("[Consensus] This build carries no committee documents: {}", kBundle);
            return;
        }
        if (QFile::exists(kFolder + '/' + kAnchor)) {
            if (readAll(kFolder + '/' + kAnchor) != anchor) {
                eLog("[Consensus] The profile follows another committee than this build: its documents stay");
            }
            return;
        }
        if (QFile::exists(kFolder + '/' + kIdentity)) {
            eLog("[Consensus] A validator profile without a trust anchor: its documents stay");
            return;
        }

        if (!QDir().mkpath(kFolder)) {
            eLog("[Consensus] Cannot create the folder for the committee documents");
            return;
        }
        for (const auto& name : kDocuments) {
            const QByteArray content = readAll(kBundle + name);
            if (content.isEmpty() || !writeAll(kFolder + '/' + name, content)) {
                eLog("[Consensus] Cannot install the committee document {}", name);
                return;
            }
        }
        eLog("[Consensus] Installed the committee documents of this build");
    }

} // namespace ConsensusDocuments
