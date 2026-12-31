// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/translation.h"
#include <algorithm>
#include <stdexcept>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <QUuid>
#include <QtEndian>
#include "common/logging/log.h"
#include "mm3d/single_screen_text_data.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/notebook_popups.h"
#include "mm3d/classic_well.h"
#include "mm3d/classic_well_dialogue.h"
#include "mm3d/classic_bomber_fan.h"
#include "mm3d/classic_owl_text_data.h"
#include "mm3d/owl_sword_text.h"
#include "mm3d/classic_owl_return_text.h"
#include "mm3d/classic_double_time_text.h"
#include "mm3d/price_text_data.h"

#ifndef ANDROID
static void InitFanText() {
    Q_INIT_RESOURCE(mm3d_fan);
}
#endif

namespace MM3D::Translation {
namespace {
constexpr int Version = 1;
constexpr qint64 MaxFile = 16 * 1024 * 1024;
const std::map<QString, U32> Slots{{"use.gmsg", 2}, {"usf.gmsg", 4}, {"uss.gmsg", 8}};
void Require(bool value, const char* error) {
    if (!value) throw std::runtime_error(error);
}
QByteArray Read(const QString& path) {
    QFile file(path);
    Require(!QFileInfo(path).isSymLink(), "Translation files must not be symbolic links.");
    Require(file.open(QIODevice::ReadOnly), "Could not read a translation file.");
    Require(file.size() > 0 && file.size() <= MaxFile, "Invalid translation file size.");
    const auto bytes = file.readAll();
    Require(bytes.size() == file.size(), "Incomplete translation file read.");
    return bytes;
}
QString Hash(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
U32 Word(const QByteArray& b, qsizetype at) {
    Require(at >= 0 && at + 4 <= b.size(), "Truncated message archive.");
    return qFromLittleEndian<U32>(b.constData() + at);
}
void Put(QByteArray& b, qsizetype at, U32 value) {
    Require(at >= 0 && at + 4 <= b.size(), "Invalid message destination.");
    qToLittleEndian(value, b.data() + at);
}
void Write(const QString& path, const QByteArray& bytes) {
    Require(QDir().mkpath(QFileInfo(path).absolutePath()), "Could not create translation directory.");
    QSaveFile file(path);
    Require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit(),
            "Could not save translation files.");
}
QString Root(const std::string& directory) {
    return QDir(QString::fromStdString(directory)).filePath("translations");
}
QJsonObject Selection(const std::string& directory) {
    const auto path = Root(directory) + "/selection.json";
    if (!QFileInfo::exists(path)) return {};
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(Read(path), &error);
    Require(error.error == QJsonParseError::NoError && doc.isObject(), "Invalid translation selection.");
    return doc.object();
}
QString PackName(const QJsonObject& selection) {
    const auto id = selection.value("pack").toString();
    const QUuid uuid(id);
    Require(!uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == id,
            "Invalid translation pack selection.");
    return id;
}
struct Message {
    U32 row{}, metadata{}, flags{};
    std::string text;
};
std::map<U32, Message> Parse(const QByteArray& bytes) {
    Require(Word(bytes, 0) == 0x47534d47 && Word(bytes, 4) == 1, "Unsupported GMSG version.");
    const U32 count = Word(bytes, 8), language = Word(bytes, 12);
    Require(count > 0 && count <= 20000 && 16 + count * 20 <= bytes.size(), "Invalid message table.");
    // One language per archive. Header bits are normalized to its USA filename
    // below; this also repairs packs with a Spanish header in usf.gmsg.
    Require(language && !(language & (language - 1)) && language <= 0x100,
            "Expected a single-language USA-compatible GMSG archive.");
    std::map<U32, Message> messages;
    U32 previous = 0;
    std::vector<std::pair<U32,U32>> ranges;
    for (U32 i = 0; i < count; ++i) {
        const U32 row = 16 + i * 20, id = Word(bytes, row) & 65535;
        const U32 offset = Word(bytes, row + 12), length = Word(bytes, row + 16);
        Require((!i || id > previous) && length && !(length & 1) && !(offset & 1) &&
                offset >= 16 + count * 20 && offset <= bytes.size() && length <= bytes.size() - offset,
                "Invalid, duplicate, unsorted or out-of-bounds message entry.");
        previous = id;
        ranges.emplace_back(offset, offset + length);
        messages.emplace(id, Message{row, Word(bytes, row + 4), Word(bytes, row + 8),
                                    std::string(bytes.constData() + offset, length)});
    }
    std::sort(ranges.begin(), ranges.end());
    for (size_t i = 1; i < ranges.size(); ++i)
        Require(ranges[i].first >= ranges[i-1].second || ranges[i] == ranges[i-1],
                "Overlapping translation message payloads.");
    return messages;
}
// Check the common line template, choice and farewell before reusing their
// attributes. A conflicting pack can still run with its own dialogue.
bool BomberCompatible(const std::map<U32, Message>& messages) {
    if (messages.size() != ClassicBombers::OriginalCount) return false;
    for (const auto& line : ClassicBombers::Dialogue::Lines)
        if (messages.contains(line.id)) return false;
    constexpr std::pair<U32, U32> required[]{
        {0x50, 0x6d1020}, {0x70c, 0xff1001}, {0x70d, 0xff0000}, {0x737, 0xff0000},
        {0x738, 0xff0001}, {0x73e, 0xff0000}, {0x73f, 0xff0000}, {0x740, 0xff1001},
        {0x741, 0xff0000}, {0x742, 0xff0000}, {0x2053, 0xff0000}, {0x2163, 0xcc0060},
    };
    for (const auto& [id, flags] : required) {
        const auto it = messages.find(id);
        if (it == messages.end() || it->second.metadata != 0x3fffffff ||
            it->second.flags != flags)
            return false;
    }
    return true;
}
// Imported messages have already passed Parse, including the overlap check.
// A rumor's closing command is edited in place, so reject even exact aliases
// of its payload. Ordinary notices only need their own table flags changed.
bool PrepareNotebook(QByteArray& bytes, const std::map<U32, Message>& messages, bool apply) {
    using namespace NotebookPopups;
    constexpr std::string_view end("\x7f\0\0\0", 4);
    constexpr std::string_view rumorEnd("\x7f\0\x31\0\0\0\x7f\0\0\0", 10);
    struct RumorEdit { U32 row, start, command; };
    std::vector<RumorEdit> edits;
    QSet<U32> starts;
    const auto unpadded = [end](std::string_view text) {
        // Some packs reserve extra UTF-16 cells after the end marker.
        while (text.size() > end.size() && !text.ends_with(end) &&
               text.back() == 0 && text[text.size() - 2] == 0)
            text.remove_suffix(2);
        return text;
    };
    for (const auto id : notices) {
        if (!id) continue;
        const auto it = messages.find(id);
        if (it == messages.end() || it->second.metadata != 0x3fffffff)
            return false;
        const auto& msg = it->second;
        const auto style = (id == 0x2151 || (id >= 0x4e47 && id <= 0x4e73)) ? 0u :
                           id == 0x2169 ? 0x360u : 0x60u;
        const auto text = unpadded(msg.text);
        if ((msg.flags & 0xffff) != style || text.size() <= end.size() || !text.ends_with(end))
            return false;
    }
    for (const auto& [id, msg] : messages) {
        if (!IsRumor(id)) continue;
        const auto text = unpadded(msg.text);
        const U32 start = Word(bytes, msg.row + 12);
        if (msg.metadata != 0x3fffffff || msg.flags != 0xff0060 ||
            text.size() <= 8 + rumorEnd.size() || !text.ends_with(rumorEnd) ||
            Word(bytes, start) != 0x32007f || Word(bytes, start + 4) != cue ||
            starts.contains(start))
            return false;
        starts.insert(start);
        edits.push_back({msg.row, start, start + U32(text.size()) - 8});
    }
    if (edits.size() != 62) return false;
    for (const auto& [id, msg] : messages)
        if (!IsRumor(id) && starts.contains(Word(bytes, msg.row + 12)))
            return false;

    if (apply) {
        for (const auto id : notices) {
            if (!id) continue;
            const auto& msg = messages.at(id);
            Put(bytes, msg.row + 8, msg.flags & 0xffff0000);
        }
        for (const auto& [row, start, command] : edits) {
            // Skip the scripted jingle and return the last advance to the Bomber.
            Put(bytes, row + 8, 0xff0000);
            Put(bytes, row + 12, start + 8);
            Put(bytes, row + 16, Word(bytes, row + 16) - 8);
            qToLittleEndian<quint16>(0x2b, bytes.data() + command);
        }
    }
    return true;
}

// Build local runtime variants from existing, tested DekUI messages. Imported game
// archives stay local. All untouched entries keep
// their original bytes, attributes and IDs. Extra capacity is allocated in the
// imported archive, not borrowed from another message or the guest stack.
Archive Prepare(QByteArray& bytes, U32 language, const QJsonObject& dialogue = {},
                FanText::Language profile = FanText::Off, bool popups = false) {
    auto messages = Parse(bytes);
    Archive archive;
    Put(bytes, 12, language);
    // Only the session-private layer is localized. Merge before allocating
    // variants so every runtime edit uses the final row and payload offsets.
    archive.bomber_compatible = profile != FanText::Off && BomberCompatible(messages);
    if (archive.bomber_compatible && ClassicBombers::NeedsDialogue()) {
        const auto expanded = ClassicBombers::MergeDialogue(
            ClassicBombers::Bytes(bytes.begin(), bytes.end()),
            [profile](auto line) { return ClassicBombers::Dialogue::LocalizeFan(line, profile); },
            false);
        if (expanded.empty() || expanded.size() > MaxFile) {
            archive.bomber_compatible = false;
        } else {
            bytes = QByteArray(reinterpret_cast<const char*>(expanded.data()), expanded.size());
            messages = Parse(bytes);
        }
    }
    archive.notebook_compatible = PrepareNotebook(bytes, messages, popups);
    if (popups && archive.notebook_compatible)
        messages = Parse(bytes); // Control variants must use the new flags and offsets.
    archive.count = Word(bytes, 8);
    const auto add = [&](U32 id, Kind kind, const std::vector<Variant>& replacements) {
        const auto found = messages.find(id);
        Require(found != messages.end(), "Translation is missing a message required by DekUI.");
        const auto& original = found->second;
        Entry e;
        e.kind = kind;
        e.variants.push_back({original.text, original.metadata, original.flags});
        e.variants.insert(e.variants.end(), replacements.begin(), replacements.end());
        if (!dialogue.isEmpty() && id != OwlSword::WaterfallId) {
            const auto forms = dialogue.value(QString::number(id, 16).rightJustified(4, '0')).toObject();
            for (unsigned i = 1; i < e.variants.size(); ++i) {
                QString name;
                switch (kind) {
                case Kind::Controls:
                    name = id == 0x1b94 ? "Time limit" :
                           i == 2 && forms.contains("Stick click") ? "Stick click" : "Standard";
                    break;
                case Kind::Price: name = QString::number(i + 1) + QChar(0xd7); break;
                case Kind::Song: name = QString("Time %1").arg(i); break;
                case Kind::Owl: name = i == 1 ? "Save" : "Resume"; break;
                }
                const auto text = QByteArray::fromBase64(forms.value(name).toString().toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
                Require(!text.isEmpty() && text.size() % 2 == 0, "Invalid localized message.");
                // Keep flags and live price metadata from the same guarded feature recipes.
                e.variants[i].text = text.toStdString();
            }
        }
        size_t capacity = 0;
        for (const auto& v : e.variants) capacity = std::max(capacity, v.text.size());
        Require(capacity <= 65536, "Translation message is too large.");
        e.capacity = U32((capacity + 3) & ~size_t(3));
        for (auto& v : e.variants) v.text.resize(e.capacity, '\0');
        while (bytes.size() % 4) bytes.append('\0');
        e.offset = U32(bytes.size());
        bytes.append(e.variants[0].text.data(), qsizetype(e.capacity));
        Put(bytes, original.row + 12, e.offset);
        Put(bytes, original.row + 16, e.capacity);
        Require(archive.entries.emplace(id, std::move(e)).second, "Overlapping DekUI message adaptations.");
    };
    // Preserve the original boat text for legacy imports.
    constexpr U32 BoatCruise = 0x09e3;
    for (const auto& r : SingleScreenText::Replacements) {
        if (r.id == BoatCruise && dialogue.isEmpty()) continue;
        const auto found = messages.find(r.id);
        Require(found != messages.end(), "Translation lacks a control-instruction message.");
        auto stick = r.text;
        for (const auto& s : SingleScreenText::StickReplacements) if (s.id == r.id) stick = s.text;
        const auto& o = found->second;
        add(r.id, Kind::Controls, {{std::string(r.text), o.metadata, o.flags},
                                  {std::string(stick), o.metadata, o.flags}});
    }
    if (!dialogue.isEmpty() && messages.contains(0x1b94)) {
        const auto& limit = messages.at(0x1b94);
        add(0x1b94, Kind::Controls, {{"", limit.metadata, limit.flags}});
    }
    // Keep the pack's original when strikes are off. Build the alternative
    // only in the temporary localized layer, leaving legacy imports intact.
    if (profile != FanText::Off && messages.contains(OwlSword::WaterfallId)) {
        const auto& line = messages.at(OwlSword::WaterfallId);
        auto text = line.text;
        if (profile == FanText::Chinese) {
            const auto encoded = ClassicBombers::Dialogue::Encode({OwlSword::WaterfallId,
                "如果你曾敲击我的石像，\n让它[展开双翼]……\f"
                "那么，刻在我脚下[石碑]上的\n[曲子]一定能帮上你的忙……"});
            text.assign(encoded.begin(), encoded.end());
        } else {
            OwlSword::WaterfallText(text, true);
        }
        if (text != line.text)
            add(OwlSword::WaterfallId, Kind::Owl, {{text, line.metadata, line.flags}});
    }
    const auto owl = messages.find(0xc01), song = messages.find(0x1b8a);
    Require(owl != messages.end() && song != messages.end() && owl->second.flags == 0xff0001 &&
            song->second.metadata == 0x3fffffff, "Incompatible save/song message attributes.");
    add(0xc01, Kind::Owl, {
        {std::string(SingleScreenText::ClassicOwlReplacements[0].text), owl->second.metadata, 0xff0000},
        {std::string(SingleScreenText::ClassicOwlReturnText), owl->second.metadata, 0xff0001}});
    std::vector<Variant> questions;
    for (auto text : ClassicDoubleTime::Questions)
        questions.push_back({std::string(text), song->second.metadata, song->second.flags});
    add(0x1b8a, Kind::Song, questions);
    for (const auto& twice : Prices::Messages) {
        const auto found = messages.find(twice.id);
        Require(found != messages.end() && found->second.metadata == twice.metadata,
                "Incompatible shopping message attributes; import was not installed.");
        const Prices::MessageEdit* thrice = nullptr;
        for (const auto& v : Prices::TripleMessages) if (v.id == twice.id) thrice = &v;
        Require(thrice != nullptr, "Missing 3x price adaptation.");
        add(twice.id, Kind::Price, {{std::string(twice.text), twice.updated, found->second.flags},
                                  {std::string(thrice->text), thrice->updated, found->second.flags}});
    }
    // Keep imported archives byte-identical to existing installations. Physical
    // variants are host-only and fit inside each entry's existing allocation.
    const auto prepare_controls=[](Entry& entry) {
        bool changed=false;
        for(const auto& variant:entry.variants) {
            std::array<std::string,3> modes;
            for(unsigned mode=1;mode<=3;++mode) {
                auto text=ControlSwap::PhysicalText(variant.text,mode,entry.capacity);
                text.resize(entry.capacity,0);
                if(text!=variant.text){modes[mode-1]=std::move(text);changed=true;}
            }
            entry.physical.push_back(std::move(modes));
        }
        if(!changed)entry.physical.clear();
        return changed;
    };
    for(auto& [id,entry]:archive.entries)
        if(entry.kind==Kind::Controls)prepare_controls(entry);
    for(const auto& [id,message]:messages) {
        if(id==BoatCruise || archive.entries.contains(id) || (message.text.find("START")==message.text.npos &&
           message.text.find("SELECT")==message.text.npos && message.text.find("ZL")==message.text.npos &&
           message.text.find("ZR")==message.text.npos))continue;
        Entry entry;
        entry.kind=Kind::Controls;
        entry.offset=Word(bytes,message.row+12);
        entry.capacity=U32(message.text.size());
        entry.variants.push_back({message.text,message.metadata,message.flags});
        if(prepare_controls(entry))archive.entries.emplace(id,std::move(entry));
    }
    archive.archive_size = U32(bytes.size());
    Require(archive.archive_size <= MaxFile, "Prepared translation is too large.");
    return archive;
}
bool AssetPath(const QString& path) {
    if (path.startsWith('/') || path.contains('\\') || path.contains(':')) return false;
    for (const auto& part : path.split('/')) if (part.isEmpty() || part == "." || part == "..") return false;
    if (path.startsWith("message/us/") && Slots.contains(path.mid(11))) return true;
    if (path.startsWith("message/") && path.endsWith(".gzf")) return true;
    return path.startsWith("menu/") && path.endsWith(".ctxb");
}
// Called only on validated source archives. The filename and header indicate
// the replaced USA slot, so neither identifies the written language.
FanText::Language DetectLanguage(const QByteArray& bytes, const QString& hash) {
    using namespace FanText;
    static const std::map<QString, Language> known{
        {"9b071256aa9341050fa8a3fae408b53601c30bde49a87ddb1043ded121ca2d24", Portuguese},
        {"1be2a2818df50d77bed511f386a706eb3b7c4cac40dceb6d4f75c4bbe12a4aac", Russian},
        {"fe6256e5424385df465f3b469dadaf8a292e25cb75e54763aea1c2a3ddefa681", Polish},
        {"cdf0e34df57c159601800f946a7259dab3d729a95efe832dd60fd43a89349c35", Arabic},
    };
    if (const auto it = known.find(hash); it != known.end()) return it->second;

    // Updated packs often retain ordinary dialogue. Look for distinct words
    // across many messages, ignoring control bytes and repeated table offsets.
    static const std::array<QStringList, Count> markers{
        QStringList{},
        QStringLiteral("você não uma são isso também mais então muito aqui").split(' '),
        QStringLiteral("что это меня тебе если тебя чтобы ещё уже здесь только").split(' '),
        QStringLiteral("nie się że jest mnie dla czy już tylko żeby teraz").split(' '),
        QStringLiteral("من في على هذا هذه إلى لكن أنت هل كان التي ذلك").split(' '),
        QStringLiteral("这 们 吗 来 说 个 么 时 还 过 没 见 会").split(' '),
    };
    std::array<QSet<QString>, Count> seen;
    std::array<unsigned, Count> hits{};
    const U32 count = Word(bytes, 8), samples = std::min(count, 256u);
    QSet<U32> offsets;
    for (U32 i = 0; i < samples; ++i) {
        const U32 row = 16 + 20 * (i * count / samples);
        const U32 offset = Word(bytes, row + 12);
        if (offsets.contains(offset)) continue;
        offsets.insert(offset);
        const auto length = std::min(Word(bytes, row + 16), 512u);
        auto text = QString::fromUtf8(bytes.constData() + offset, length)
                        .normalized(QString::NormalizationForm_KC).toLower();
        for (auto& ch : text) if (!ch.isLetter()) ch = ' ';
        const auto words = text.split(' ', Qt::SkipEmptyParts);
        for (unsigned lang = 1; lang < Count; ++lang) {
            bool hit = false;
            for (const auto& word : markers[lang]) {
                // Some Arabic patches store shaped text in visual order.
                bool found = lang == Chinese ? text.contains(word) : words.contains(word);
                if (!found && lang == Arabic) {
                    auto reversed = word;
                    std::reverse(reversed.begin(), reversed.end());
                    found = words.contains(reversed);
                }
                if (found) {
                    seen[lang].insert(word);
                    hit = true;
                }
            }
            if (hit) ++hits[lang];
        }
    }
    const auto best = std::max_element(hits.begin(), hits.end());
    const auto winner = static_cast<Language>(best - hits.begin());
    if (*best < 24 || *best * 5 < samples || seen[winner].size() < 5) return Off;
    for (unsigned lang = 1; lang < Count; ++lang)
        if (lang != winner && hits[lang] * 10 >= *best) return Off;
    return winner;
}

std::shared_ptr<Pack> LoadPack(const QString& path, FanText::Language* detected = nullptr) {
    const auto manifest = QJsonDocument::fromJson(Read(path + "/manifest.json")).object();
    Require(manifest.value("version").toInt() == Version, "Translation needs to be imported again for this version.");
    const auto files = manifest.value("files").toObject();
    Require(!files.isEmpty() && files.size() <= 2048, "Invalid translation manifest.");
    auto pack = std::make_shared<Pack>();
    qint64 total = 0;
    for (auto it = files.begin(); it != files.end(); ++it) {
        const auto relative = it.key();
        Require(AssetPath(relative), "Unsupported translation asset path.");
        const auto original = Read(path + "/source/" + relative);
        Require(Hash(original) == it.value().toString(), "Imported translation changed or is damaged; reimport it.");
        total += original.size();
        Require(total <= 128 * 1024 * 1024, "Translation pack is too large.");
        QByteArray expected = original;
        if (relative.startsWith("message/us/") && Slots.contains(relative.mid(11))) {
            const U32 language = Slots.at(relative.mid(11));
            pack->archives.emplace(language, Prepare(expected, language));
            if (detected) {
                const auto guess = DetectLanguage(original, it.value().toString());
                // One artwork setting applies to all slots. Require agreement.
                if (pack->archives.size() == 1) *detected = guess;
                else if (*detected != guess) *detected = FanText::Off;
            }
        }
        Require(Read(path + "/romfs/" + relative) == expected,
                "Prepared translation changed or is damaged; reimport it.");
    }
    Require(!pack->archives.empty(), "Translation contains no supported message archives.");
    // Refuse unlisted files, including code/layout patches, in the mounted layer.
    QDirIterator iterator(path + "/romfs", QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
                          QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        iterator.next();
        Require(!iterator.fileInfo().isSymLink(), "Imported translation contains a symbolic link.");
        if (iterator.fileInfo().isFile())
            Require(files.contains(QDir(path + "/romfs").relativeFilePath(iterator.filePath())),
                    "Unregistered file in imported translation; reimport it.");
    }
    pack->romfs = (path + "/romfs/").toStdString();
    return pack;
}
}

bool Requested(const std::string& directory) {
    try { return Selection(directory).value("enabled").toBool(false); }
    catch (...) { return false; }
}
bool Installed(const std::string& directory) {
    try { return QFileInfo::exists(Root(directory) + "/" + PackName(Selection(directory)) + "/manifest.json"); }
    catch (...) { return false; }
}
bool SetEnabled(const std::string& directory, bool enabled) {
    try {
        auto selection = Selection(directory);
        if (enabled) (void)LoadPack(Root(directory) + "/" + PackName(selection));
        selection.insert("enabled", enabled);
        Write(Root(directory) + "/selection.json", QJsonDocument(selection).toJson());
        ++preferences_revision;
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "Translation preference: {}", e.what());
        return false;
    }
}
std::string Import(const std::string& source, const std::string& directory) {
    try {
        QString input = QString::fromStdString(source);
        if (QDir(input + "/romfs").exists()) input += "/romfs";
        Require(QDir(input + "/message/us").exists(), "Choose a romfs folder containing message/us/*.gmsg.");
        Require(!QFileInfo(input).isSymLink(), "Choose a real translation directory.");
        Require(QDir().mkpath(Root(directory)), "Could not create translation storage.");
        QTemporaryDir stage(Root(directory) + "/.import-XXXXXX");
        Require(stage.isValid(), "Could not prepare translation import.");
        QJsonObject hashes;
        qint64 total = 0;
        unsigned archives = 0;
        QDirIterator iterator(input, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            iterator.next();
            Require(!iterator.fileInfo().isSymLink(), "Translation folders must not contain symbolic links.");
            if (!iterator.fileInfo().isFile()) continue;
            const auto relative = QDir(input).relativeFilePath(iterator.filePath());
            if (!AssetPath(relative)) continue; // Ignore backups and unrelated patches.
            const auto original = Read(iterator.filePath());
            total += original.size();
            Require(total <= 128 * 1024 * 1024 && hashes.size() < 2048, "Translation pack is too large.");
            QByteArray prepared = original;
            if (relative.startsWith("message/us/") && Slots.contains(relative.mid(11))) {
                (void)Prepare(prepared, Slots.at(relative.mid(11)));
                ++archives;
            }
            Write(stage.path() + "/source/" + relative, original);
            Write(stage.path() + "/romfs/" + relative, prepared);
            hashes.insert(relative, Hash(original));
        }
        Require(archives > 0, "No supported USA message archives were found.");
        Write(stage.path() + "/manifest.json", QJsonDocument(QJsonObject{{"version", Version}, {"files", hashes}}).toJson());
        FanText::Language detected = FanText::Off;
        (void)LoadPack(stage.path(), &detected);
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto destination = Root(directory) + "/" + id;
        Require(QDir().rename(stage.path(), destination), "Could not finish translation import.");
        stage.setAutoRemove(false);
        // Publish last. Existing selections, standard mods, saves and settings
        // remain intact if validation or staging fails. Previous packs are kept.
        Write(Root(directory) + "/selection.json",
              QJsonDocument(QJsonObject{{"pack", id}, {"enabled", true}, {"language", "auto"},
                                        {"detected", FanText::Codes[detected]}}).toJson());
        ++preferences_revision;
        return {};
    } catch (const std::exception& e) { return e.what(); }
}
static LanguageChoice LanguageFrom(const QJsonObject& selection) {
    if (selection.isEmpty()) return {};
    // Legacy packs without a language key used the English fallback.
    const bool automatic = selection.value("language").toString() == "auto";
    const auto code = selection.value(automatic ? "detected" : "language").toString();
    for (unsigned i = 1; i < FanText::Count; ++i)
        if (code == FanText::Codes[i]) return {automatic, static_cast<FanText::Language>(i)};
    return {automatic, FanText::Off};
}
LanguageChoice PreferredLanguage(const std::string& directory) {
    try { return LanguageFrom(Selection(directory)); }
    catch (...) { return {}; }
}
bool SetLanguage(const std::string& directory, std::optional<FanText::Language> value) {
    if ((value && *value >= FanText::Count) || !Installed(directory)) return false;
    try {
        auto selection = Selection(directory);
        if (!value && !selection.contains("detected")) {
            FanText::Language detected = FanText::Off;
            (void)LoadPack(Root(directory) + "/" + PackName(selection), &detected);
            selection.insert("detected", FanText::Codes[detected]);
        }
        selection.insert("language", value ? FanText::Codes[*value] : "auto");
        Write(Root(directory) + "/selection.json", QJsonDocument(selection).toJson());
        ++preferences_revision;
        return true;
    } catch (...) { return false; }
}

// Regenerate the selected pack in a session-private layer. Neither a preference
// change nor a failed conversion may overwrite a mounted archive or an import.
static void Localize(Pack& pack, const QString& root, FanText::Language language, bool popups) {
#ifndef ANDROID
    static const bool ready = (InitFanText(), true);
    (void)ready;
#endif
    QJsonObject dialogue;
    if (language != FanText::Off) {
        const auto path = QString(":/mm3d/fan/%1/dialogue.json").arg(FanText::Codes[language]);
        dialogue = QJsonDocument::fromJson(Read(path)).object();
        Require(!dialogue.isEmpty(), "Missing fan translation data.");
    }
    auto session = std::make_shared<QTemporaryDir>(root + "/.session-XXXXXX");
    Require(session->isValid(), "Cannot stage translated text.");
    unsigned mask = 0;
    const auto files = QJsonDocument::fromJson(Read(root + "/manifest.json")).object()["files"].toObject();
    for (auto it = files.begin(); it != files.end(); ++it) {
        const auto relative = it.key();
        Require(AssetPath(relative), "Invalid translation asset.");
        auto bytes = Read(root + "/source/" + relative);
        Require(Hash(bytes) == it.value().toString(), "Translation source changed.");
        if (relative.startsWith("message/us/") && Slots.contains(relative.mid(11))) {
            const auto slot = Slots.at(relative.mid(11));
            auto& archive = pack.archives.at(slot);
            archive = Prepare(bytes, slot, dialogue, language, popups);
            if (ClassicWell::requested) {
                ResourceBytes::Bytes copy(bytes.begin(), bytes.end());
                if (ClassicWell::PrepareClues(copy, slot, true, true, language) && copy.size() <= MaxFile) {
                    bytes = QByteArray(reinterpret_cast<const char*>(copy.data()), copy.size());
                    archive.archive_size = U32(bytes.size());
                }
            }
            if (language != FanText::Off)
                mask |= slot;
        }
        Write(session->path() + "/" + relative, bytes);
    }
    pack.romfs = (session->path() + "/").toStdString();
    pack.session_files = session;
    FanText::slots_mask.store(mask);
    FanText::mounted.store(language);
}

#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
static std::unique_ptr<QTemporaryDir> preview;

bool PreviewActive() {
    return preview && Region::active_title.load() == Region::USA;
}

std::string PreparePreview(const std::string& code, const std::string& source) {
    auto temp = std::make_unique<QTemporaryDir>();
    if (!temp->isValid()) return "Could not create translation preview directory.";
    if (code != "en") {
        const auto& codes = FanText::Codes;
        const auto it = std::find(codes.begin() + 1, codes.end(), code);
        if (it == codes.end()) return "Unknown translation preview language.";
        const auto directory = temp->path().toStdString();
        if (auto error = Import(source, directory); !error.empty()) return error;
        if (!SetLanguage(directory, static_cast<FanText::Language>(it - codes.begin())))
            return "Could not select the preview language.";
    }
    preview = std::move(temp);
    return {};
}
#endif

int SessionPack::GameLanguage(int preferred) {
    if (Region::active_title != Region::USA) return preferred;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
    if (PreviewActive()) preferred = 1; // English preview also works without a pack.
#endif
    const std::lock_guard lock(mutex);
    if (!value || value->archives.empty()) return preferred;
    if (!game_language) {
        // Validated archives are keyed by GMSG slot in English, French, Spanish
        // order. These differ from the console's CFG language identifiers.
        const auto slot = PlayerSettings::BootTextLanguage(preferred);
        const auto selected = value->archives.contains(slot) ? slot : value->archives.begin()->first;
        game_language = selected == 4 ? 2 : selected == 8 ? 5 : 1;
        LOG_INFO(Frontend, "Fan translation language: preferred CFG={}, session CFG={}, GMSG slot={}",
                 preferred, *game_language, selected);
    }
    return *game_language;
}

std::string Mount(const std::string& profile) {
    active.store(nullptr);
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
    const auto directory = PreviewActive() ? preview->path().toStdString() : profile;
#else
    const auto& directory = profile;
#endif
    try {
        const auto selection = Selection(directory);
        if (!selection.value("enabled").toBool(false)) return {};
        const auto root = Root(directory) + "/" + PackName(selection);
        const auto pack = LoadPack(root);
        const auto language = LanguageFrom(selection).resolved;
        // Check every selectable slot before changing any of the session files.
        const bool popups = NotebookPopups::requested && pack->SupportsNotebook();
        if (language != FanText::Off || ClassicWell::requested || popups)
            Localize(*pack, root, language, popups);
        const bool prepared = popups && pack->SupportsNotebook();
        if (popups && !prepared) {
            // If another restoration changed compatibility, discard the whole
            // temporary layer and rebuild every slot without pop-up edits.
            Localize(*pack, root, language, false);
        }
        active.store(pack);
        NotebookPopups::enabled = prepared;
        LOG_INFO(Frontend, "Imported translation enabled with guarded DekUI message fallbacks");
        return pack->romfs;
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "Translation not mounted; using standard resources: {}", e.what());
        return {};
    }
}
}
