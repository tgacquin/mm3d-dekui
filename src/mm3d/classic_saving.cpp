// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/region.h"
#include "mm3d/native_snapshot.h"
#include "mm3d/classic_fairies.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/notebook_popups.h"
#include "mm3d/classic_saving.h"
#include "mm3d/classic_save_store.h"
#include <array>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <mutex>
#include <fstream>
#include <chrono>

namespace MM3D::ClassicSaving {
namespace {
std::mutex mutex;
std::array<QString,3> paths;
std::string status;
std::chrono::steady_clock::time_point marker_checked{};
unsigned marker_mask=0;
std::uint32_t last_message=0xffffffffu;
void Trace(const std::string& message) {
    std::ofstream log("/tmp/dekui-classic-runtime.log", std::ios::app);
    if (log) log << message << '\n';
}
bool Fail(const QString& message) { status=message.toStdString(); Trace(status); return false; }
QByteArray ReadNative(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size()!=Store::SnapshotSize) return {};
    return file.readAll();
}
bool Valid(const QByteArray& bytes) {
    static_assert(Store::SnapshotSize == NativeSnapshot::Size);
    return NativeSnapshot::Valid({reinterpret_cast<const std::uint8_t*>(bytes.data()), size_t(bytes.size())});
}
QString Directory(unsigned slot) { return QFileInfo(paths[slot]).absolutePath()+"/dekui-classic"; }
}
void ObserveMessage(std::uint32_t id) {
    std::scoped_lock lock(mutex);
    if (!enabled || id==last_message) return;
    last_message=id;
    Trace("message id=0x"+QString::number(id,16).toStdString());
}
void StartSession(std::uint64_t title, const std::string& directory) {
    // Read these restart-only options before mounting RomFS. The overlay may
    // not be initialized yet and its live settings must not change this session.
    ClassicBombers::resources_ready = false;
    ClassicBombers::status = ClassicBombers::Status::Waiting;
    QFile profile(QString::fromStdString(directory) + "presentation.json");
    QJsonObject settings;
    if (!directory.empty() && profile.open(QIODevice::ReadOnly))
        settings = QJsonDocument::fromJson(profile.readAll()).object();
    NotebookPopups::StartSession(title, settings.value("classic_notebook_popups").toBool());
    ClassicBombers::requested = settings.value("classic_bombers").toBool();
    std::scoped_lock lock(mutex);
    Region::active_title = title;
    ClassicFairies::active = false;
    ClassicFairies::status = ClassicFairies::Status::Waiting;
    paths = {};
    marker_checked = {};
    marker_mask = 0;
    resume_notice = false;
    resume_text_active = false;
    last_message = 0xffffffffu;
    status.clear();
}
void RegisterPath(const std::string& path) {
    // Exact title and slot; other games/system archives are never touched.
    const auto full=QDir::fromNativeSeparators(QString::fromStdString(path));
    std::scoped_lock lock(mutex);
    const auto title = Region::active_title.load();
    if (!Region::Supported(title)) return;
    const auto directory = QStringLiteral("/title/00040000/%1/data/00000001/")
                               .arg(static_cast<quint32>(title), 8, 16, QChar(u'0'));
    for(unsigned slot=0;slot<3;++slot) {
        if (!full.endsWith(directory + QStringLiteral("save%1.bin").arg(slot))) continue;
        paths[slot]=full;marker_checked={};
        Trace("path slot="+std::to_string(slot)+" "+full.toStdString());
    }
}
bool BeginWrite(unsigned slot,Kind kind) {
    std::scoped_lock lock(mutex);
    Trace("begin slot="+std::to_string(slot)+" kind="+std::to_string(int(kind)));
    if(slot>=3||paths[slot].isEmpty()) return Fail("Classic saving: native save path has not been observed.");
    if(kind==Kind::Cycle) return true;
    Store store(Directory(slot)); Store::State state; QString error;
    if(!store.Read(slot,state,error)) return Fail(error);
    const auto native=ReadNative(paths[slot]);
    if(state.permanent.isEmpty()||!Valid(state.permanent)||
       (native!=state.permanent&&native!=state.suspend))
        return Fail("Classic saving starts after the next successful Song of Time cycle save.");
    return true;
}
bool FinishWrite(unsigned slot,Kind kind) {
    std::scoped_lock lock(mutex);
    if(slot>=3||paths[slot].isEmpty()) return Fail("Classic saving: save path unavailable.");
    const auto native=ReadNative(paths[slot]);
    Trace("finish slot="+std::to_string(slot)+" kind="+std::to_string(int(kind))+" bytes="+std::to_string(native.size()));
    if(!Valid(native))return Fail("Classic saving: native save verification failed; not quitting.");
    const bool owl=static_cast<unsigned char>(native[0x351e])!=0;
    if((kind==Kind::Owl)!=owl)return Fail("Classic saving: unexpected snapshot type; not quitting.");
    Store store(Directory(slot));QString error;
    const bool ok=kind==Kind::Cycle?store.CommitCycle(slot,native,error):store.CommitSuspend(slot,native,error);
    if(!ok)return Fail(error);
    marker_checked={};
    status=kind==Kind::Cycle?"Classic cycle checkpoint saved.":"Classic owl save completed.";
    Trace(status);
    return true;
}
bool CopySlot(unsigned source, unsigned destination) {
    std::scoped_lock lock(mutex);
    if (source >= 3 || destination >= 3 || source == destination || paths[destination].isEmpty())
        return Fail("Classic copy: invalid native save slots.");

    // Both slots belong to the archive that just completed the write.
    const auto dir = QFileInfo(paths[destination]).absoluteDir();
    Store store(Directory(destination));
    Store::State state;
    QString error;
    if (!store.Read(source, state, error)) return Fail(error);
    QByteArray permanent, suspend;
    if (!state.permanent.isEmpty()) {
        const auto original = ReadNative(dir.filePath(QString("save%1.bin").arg(source)));
        const bool pending = !state.suspend.isEmpty() && original == state.suspend;
        if (pending || original == state.permanent) {
            // The game serializes the destination again and recalculates its
            // CRC. Bind its active checkpoint to those exact bytes.
            const auto copy = ReadNative(paths[destination]);
            if (!Valid(state.permanent) || !Valid(original) || !Valid(copy) ||
                state.permanent[0x351e] != 0 || (copy[0x351e] != 0) != pending)
                return Fail("Classic copy: checkpoint verification failed.");
            permanent = pending ? state.permanent : copy;
            if (pending) suspend = copy;
        } else if (!Valid(original)) {
            return Fail("Classic copy: could not verify the source save.");
        }
    }
    if (!store.ReplaceFromCopy(destination, permanent, suspend, error)) return Fail(error);
    marker_checked = {};
    return true;
}
bool Resume(unsigned slot,std::span<const std::uint8_t> loaded) {
    std::scoped_lock lock(mutex);
    resume_notice=false;resume_text_active=false;
    Trace("resume slot="+std::to_string(slot)+" bytes="+std::to_string(loaded.size()));
    if(slot>=3||paths[slot].isEmpty())return false;
    Store store(Directory(slot));Store::State state;QString error;
    if(!store.Read(slot,state,error))return Fail(error);
    if(state.suspend.isEmpty())return true;
    const QByteArray bytes(reinterpret_cast<const char*>(loaded.data()),loaded.size());
    // Native disk identity prevents a copied/erased/replaced slot from reviving
    // stale checkpoints. File-select previews never call this method.
    if(bytes!=state.suspend||ReadNative(paths[slot])!=bytes)return true;
    if(!Valid(state.permanent)||!Valid(bytes))return Fail("Classic resume checksum failed; owl save retained.");
    // Atomically replace the native slot FIRST. A process interruption between
    // these commits leaves a permanent slot plus a stale receipt, never a lost
    // permanent checkpoint. Stale receipts are inert unless the native bytes match.
    QSaveFile native(paths[slot]);native.setDirectWriteFallback(false);
    if(!native.open(QIODevice::WriteOnly)||native.write(state.permanent)!=state.permanent.size()||!native.commit())
        return Fail("Could not consume owl save; owl save remains available.");
    if(!store.Consume(slot,state.receipt,error))return Fail(error);
    marker_checked={};
    if(enabled.load()) resume_notice.store(true);
    status="Owl save resumed once; permanent cycle checkpoint retained.";
    Trace(status+" notice="+std::to_string(resume_notice.load()));
    return true;
}
unsigned PendingMask() {
    if(!enabled)return 0;
    std::scoped_lock lock(mutex);
    const auto now=std::chrono::steady_clock::now();
    if(now-marker_checked<std::chrono::milliseconds(250))return marker_mask;
    marker_checked=now;marker_mask=0;
    for(unsigned slot=0;slot<3;++slot) {
        if(paths[slot].isEmpty())continue;
        Store store(Directory(slot));Store::State state;QString error;
        if(store.Read(slot,state,error)&&!state.suspend.isEmpty()&&
           ReadNative(paths[slot])==state.suspend&&Valid(state.suspend))marker_mask|=1u<<slot;
    }
    return marker_mask;
}
std::string Status() { std::scoped_lock lock(mutex);return status; }
} // namespace MM3D::ClassicSaving
