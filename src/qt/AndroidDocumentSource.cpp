#include "AndroidDocumentSource.h"

#include <QFile>
#include <QJniEnvironment>
#include <QJniObject>
#include <QIODevice>
#include <QtCore/qnativeinterface.h>

#include <cstddef>
#include <utility>
#include <QCoreApplication>

namespace {

    class AndroidDocumentReader final : public PeerFileReader {
    public:
        explicit AndroidDocumentReader(QJniObject descriptor)
        : m_descriptor(std::move(descriptor)) {
            const jint fd = m_descriptor.callMethod<jint>("getFd", "()I");
            m_open = fd >= 0 && m_file.open(fd, QIODevice::ReadOnly,
                                            QFileDevice::DontCloseHandle);
        }

        bool is_open() const { return m_open; }

        std::ptrdiff_t read(std::uint8_t *buffer, std::size_t capacity) override {
            const qint64 bytes = m_file.read(reinterpret_cast<char *>(buffer),
                                             static_cast<qint64>(capacity));

            if (bytes < 0) return -1;
            return static_cast<std::ptrdiff_t>(bytes);
        }

    private:
        //keep java ParcelFileDescriptor alive while QFile uses it fd
        QJniObject m_descriptor;
        QFile m_file;
        bool m_open = false;
    };


    class AndroidDocumentFileSource final : public PeerFileSource {
    public:
        AndroidDocumentFileSource(QString uri, std::string key, uint64_t size)
        : m_uri(std::move(uri)), m_key(std::move(key)), m_size(size) {}

        const std::string &key() const override { return m_key; }
        uint64_t size() const override { return m_size; }

        std::unique_ptr<PeerFileReader> open() const override {
        QJniObject context{QNativeInterface::QAndroidApplication::context()};
        if (!context.isValid()) return {};

            QJniObject resolver = context.callObjectMethod(
                "getContentResolver", "()Landroid/content/ContentResolver;");
            QJniObject uri = QJniObject::callStaticObjectMethod(
                "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
                QJniObject::fromString(m_uri).object());
            if (!resolver.isValid() || !uri.isValid()) return {};

            QJniObject mode = QJniObject::fromString("r");
            QJniObject descriptor = resolver.callObjectMethod(
                "openFileDescriptor",
                "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;",
                uri.object(), mode.object());
            if (!descriptor.isValid()) return {};

            auto reader = std::make_unique<AndroidDocumentReader>(std::move(descriptor));
            if (!reader->is_open()) return {};
            return std::unique_ptr<PeerFileReader>(reader.release());

    }

    private:
        QString m_uri;
        std::string m_key;
        uint64_t m_size;

};

bool queryDocumentMetadata(const QJniObject &resolver, const QJniObject &uri,
                           QString *displayName, uint64_t *size) {
        QJniEnvironment env;
        jclass stringClass = env->FindClass("java/lang/String");
        if (!stringClass) return false;

        jobjectArray projection = env->NewObjectArray(2, stringClass, nullptr);
    env->DeleteLocalRef(stringClass);
    if (!projection) return false;

    jstring nameCol = env->NewStringUTF("_display_name");
    jstring sizeCol = env->NewStringUTF("_size");
    env->SetObjectArrayElement(projection, 0, nameCol);
    env->SetObjectArrayElement(projection, 1, sizeCol);
    env->DeleteLocalRef(nameCol);
    env->DeleteLocalRef(sizeCol);
    qDebug() << "At line 97 of AndroidDocumentSource";
    QJniObject cursor = resolver.callObjectMethod(
        "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
         uri.object(), projection, nullptr, nullptr, nullptr);
    env->DeleteLocalRef(projection);
    if(!cursor.isValid()) return false;
    if (!cursor.callMethod<jboolean>("moveToFirst", "()Z")) {
        cursor.callMethod<void>("close", "()V");
        return false;
    }
    auto columnIndex = [&cursor](const char *colName) {
        QJniObject name = QJniObject::fromString(QString::fromLatin1(colName));
        return cursor.callMethod<jint>("getColumnIndex", "(Ljava/lang/String;)I",
                                       name.object());
    };
    qDebug() << "At line 110 of AndroidDocumentSource";

    const jint nameIndex = columnIndex("_display_name");
    const jint sizeIndex = columnIndex("_size");
    if (nameIndex < 0) {
        cursor.callMethod<void>("close", "()V");
        return false;
    }

    QJniObject name = cursor.callObjectMethod("getString", "(I)Ljava/lang/String;",
                                              nameIndex);
    qDebug() << "At line 121 of AndroidDocumentSource" << name.toString();

    *displayName = name.toString();
    *size = 0; //providers may not report a size

    if (sizeIndex >= 0
        && !cursor.callMethod<jboolean>("isNull", "(I)Z", sizeIndex)) {
        const jlong documentSize =
        cursor.callMethod<jlong>("getLong", "(I)J", sizeIndex);
    if (documentSize >= 0)
        *size = static_cast<uint64_t>(documentSize);
        }
    cursor.callMethod<void>("close", "()V");

    return !displayName->isEmpty();
}
} //namespace

std::shared_ptr<const PeerFileSource> createAndroidDocumentSource(
    const QString &contentUri, QString *errorMessage) {
        auto fail = [errorMessage](const QString &message) {
            if (errorMessage) *errorMessage = message;
            return std::shared_ptr<const PeerFileSource>{};
        };

    QJniObject context(QNativeInterface::QAndroidApplication::context());
    if (!context.isValid()) return fail(QStringLiteral("Android context unavailable"));

    QJniObject resolver = context.callObjectMethod(
        "getContentResolver", "()Landroid/content/ContentResolver;");
    QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
         QJniObject::fromString(contentUri).object());
    if (!resolver.isValid() || !uri.isValid()) return fail(QStringLiteral("Could not open doc uri."));

   QString displayName;
   uint64_t size = 0;
   if (!queryDocumentMetadata(resolver, uri, &displayName, &size)) {
       return fail(QStringLiteral("Document provider did not report a display name."));

        }
        const QByteArray utf8Name = displayName.toUtf8();
        if (utf8Name.isEmpty() || utf8Name.size() >= 256) return fail(QStringLiteral("The selected file name is too long to share."));

    return std::make_shared<AndroidDocumentFileSource>(
        contentUri, utf8Name.toStdString(), size);


}

