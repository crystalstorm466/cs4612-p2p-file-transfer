#ifndef ANDROID_DOCUMENT_SOURCE_H
#define ANDROID_DOCUMENT_SOURCE_H

#include "peer.h"
#include <QString>
#include <cstdint>
#include <memory>

// Creates a streamable source for a content://documet URI.
// Android APIs remain isolated so p2p_core can only see platform-netural PeerFileSource interface




std::shared_ptr<const PeerFileSource> createAndroidDocumentSource(
    const QString &contentUri, QString *errorMessage = nullptr);

#endif
