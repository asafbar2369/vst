#include "Librarian.h"

#include "Processor.h"
#include "app/loader.h"

namespace prog = kv::prog;
namespace sysex = kv::sysex;
using k2::app::Loader;

namespace {

constexpr juce::uint32 kPatience = 15000;  // ms for an answer: the OS lists some twenty objects in a second
constexpr size_t kUndo = 200;

std::vector<sysex::Answer> split(const std::vector<uint8_t>& all) {
    std::vector<sysex::Answer> v;
    for (size_t i = 0; i < all.size();) {
        const auto end = std::find(all.begin() + std::ptrdiff_t(i), all.end(), 0xF7);
        if (end == all.end()) break;
        if (auto a = sysex::parse({all.begin() + std::ptrdiff_t(i), end + 1})) v.push_back(std::move(*a));
        i = size_t(end + 1 - all.begin());
    }
    return v;
}

// The OS says nothing to a READ of an object that is not there, so a DIR follows, which it always answers.
std::vector<uint8_t> readQuestion(int hash) {
    auto q = sysex::readObject(0, hash);
    const auto dir = sysex::dir(0, hash);
    q.insert(q.end(), dir.begin(), dir.end());
    return q;
}
const sysex::Answer* written(const std::vector<sysex::Answer>& answers) {
    for (const auto& a : answers)
        if (a.msg == sysex::Write && a.ok) return &a;
    return nullptr;
}

}  // namespace

void Librarian::reset() {
    queue_.clear();
    if (waiting_) processor_.withEngine([](k2::app::Engine& e) { e.objects().giveUp(); });
    waiting_.reset();
    programs_.clear();
    for (const auto& [id, name] : processor_.factoryNames()) programs_[id] = {name, false};
    selected_ = wanted_ = loaded_ = 0;
    program_ = nullptr;
    effect_ = nullptr;
    effectLoaded_ = -1;
    dirty_ = dirtyEffect_ = listed_ = false;
    trouble_ = {};
    undo_.clear();
    redo_.clear();
    ++changes_;
}

void Librarian::ask(Bytes question, std::initializer_list<int> last, std::function<void(const std::vector<sysex::Answer>&)> done) {
    queue_.push_back({std::move(question), last, std::move(done)});
}

void Librarian::refresh() {
    const bool all = processor_.factoryNames().empty();  // a memory from elsewhere: the names in ROM are asked for as well, which takes longer
    for (int bank = 0; bank < 10; ++bank)
        ask(Loader::dirBank(kv::Program_, bank, !all), {sysex::EndOfBank}, [this, bank](const std::vector<sysex::Answer>& answers) {
            std::map<int, Entry> now;
            for (const auto& [id, name] : processor_.factoryNames())
                if (id / 100 == bank) now[id] = {name, false};
            for (const auto& a : answers)
                if (a.msg == sysex::Info) now[a.id] = {juce::String(a.name).trimEnd(), a.inRam};
            for (auto i = programs_.lower_bound(bank * 100); i != programs_.end() && i->first < bank * 100 + 100;) i = programs_.erase(i);
            // What the first start made without a setup ROM is in RAM, and gone when the user deletes it.
            for (const auto& [id, entry] : now)
                if (entry.ram || processor_.os() != kNoSetup) programs_[id] = entry;
            ++changes_;
        });
}

void Librarian::tick() {
    std::optional<Bytes> answer;
    bool taken = false;
    const bool on = processor_.withEngine([&](k2::app::Engine& e) {
        auto& link = e.objects();
        if (waiting_) {
            Bytes all;
            if (link.take(all)) answer = std::move(all);
            else if (juce::Time::getMillisecondCounter() - since_ > kPatience) link.giveUp(), answer = Bytes();
        } else if (!queue_.empty() && !link.busy()) {
            taken = link.ask(queue_.front().question, queue_.front().last);
        }
    });
    if (!on) return;
    if (taken) {
        waiting_ = std::move(queue_.front());
        queue_.pop_front();
        since_ = juce::Time::getMillisecondCounter();
        return;
    }
    if (answer) {
        const auto job = std::move(*waiting_);
        waiting_.reset();
        if (job.done) job.done(split(*answer));
        return;
    }
    if (waiting_ || !queue_.empty()) return;
    if (dirty_ && program_) {
        dirty_ = false;
        const auto sent = program_;
        write(*sent, [this, sent](bool good) {
            trouble_ = good ? juce::String() : "The K2000 did not take the change: its memory may be full.";
            programs_[sent->id()] = {juce::String(sent->name), true};
            ++changes_;
        });
    } else if (dirtyEffect_ && effect_) {
        dirtyEffect_ = false;
        write(*effect_);
    } else if (!listed_) {
        listed_ = true;
        refresh();
    } else if (selected_ && loaded_ != selected_) {
        readProgram();
    } else if (program_ && effectLoaded_ != effectStored()) {
        readEffect();
    }
}

void Librarian::write(const kv::Object& o, std::function<void(bool)> done) {
    ask(sysex::write(0, o.hash, o.name, sysex::objectBytes(o)), {sysex::Info, sysex::Dack, sysex::Dnak}, [done](const std::vector<sysex::Answer>& a) {
        if (done) done(!a.empty() && a.back().msg != sysex::Dnak);
    });
}

void Librarian::screen(const k2::app::Picture& p) {
    const std::string text(p.text.begin(), p.text.end());
    if (text.compare(0, 11, "ProgramMode") != 0) return;
    const juce::String line(text.substr(3 * 40 + 20, 20));
    const int id = line.substring(0, 3).trim().getIntValue();
    if (id <= 0 || !juce::CharacterFunctions::isDigit(line[2])) return;
    if (wanted_ && id != wanted_ && juce::Time::getMillisecondCounter() - since_ < 1500) return;  // on its way
    wanted_ = 0;
    if (id == selected_) return;
    selected_ = id;
    ++changes_;
}

juce::String Librarian::nameOf(int id) const {
    const auto i = programs_.find(id);
    return i == programs_.end() ? juce::String() : i->second.name;
}

void Librarian::select(int id) {
    if (id < 1 || id > 999) return;
    const auto bytes = sysex::selectProgram(processor_.basicChannel(), id);
    ask({bytes.begin(), bytes.end()}, {});
    selected_ = wanted_ = id;
    ++changes_;
}

void Librarian::step(int by) {
    if (programs_.empty()) return;
    auto i = programs_.lower_bound(selected_);
    if (by > 0) {
        if (i != programs_.end() && i->first == selected_) ++i;
        if (i == programs_.end()) i = programs_.begin();
    } else {
        if (i == programs_.begin()) i = programs_.end();
        --i;
    }
    select(i->first);
}

void Librarian::readProgram() {
    const int id = loaded_ = selected_;
    if (program_ && program_->id() != id) program_ = nullptr;
    undo_.clear();
    redo_.clear();
    ++changes_;
    ask(readQuestion(kv::makeHash(id, kv::Program_)), {sysex::Info}, [this, id](const std::vector<sysex::Answer>& answers) {
        if (id != selected_) return;
        program_ = nullptr;
        trouble_ = "Program " + juce::String(id) + " can't be read.";
        if (const auto* a = written(answers)) {
            if (auto segments = sysex::fileSegments(a->data)) {
                auto p = std::make_shared<const kv::Program>(kv::makeHash(id, kv::Program_), a->name, std::move(*segments));
                const auto why = prog::whyNotEditable(*p);
                trouble_ = why;
                if (why.empty()) program_ = p;
            }
        }
        ++changes_;
    });
}

void Librarian::edit(const Program& next, const juce::String& what) {
    if (!next || !program_ || next == program_) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (what.isEmpty() || what != last_ || now - lastEdit_ > 1500 || undo_.empty()) {
        undo_.push_back(program_);
        if (undo_.size() > kUndo) undo_.erase(undo_.begin());
    }
    last_ = what;
    lastEdit_ = now;
    redo_.clear();
    program_ = next;
    dirty_ = true;
    ++changes_;
}

void Librarian::swap(std::vector<Program>& from, std::vector<Program>& to) {
    if (from.empty() || !program_) return;
    to.push_back(program_);
    program_ = from.back();
    from.pop_back();
    last_ = {};
    dirty_ = true;
    ++changes_;
}

int Librarian::effectStored() const { return program_ ? prog::get(*program_, prog::Global, prog::field("effect", "effect")) : -1; }

void Librarian::useEffect(int stored) {
    if (program_) edit(prog::set(program_, prog::Global, prog::field("effect", "effect"), stored));
}

void Librarian::readEffect() {
    const int stored = effectLoaded_ = effectStored();
    effect_ = nullptr;
    ++changes_;
    ask(readQuestion(kv::prog::effectHash(stored)), {sysex::Info}, [this, stored](const std::vector<sysex::Answer>& answers) {
        const auto* a = written(answers);
        if (stored != effectLoaded_ || !a) return;
        const auto e = std::make_shared<const kv::Plain>(kv::prog::effectHash(stored), a->name, a->data);
        if (kv::effect::whyNotEditable(*e).empty()) effect_ = e;
        ++changes_;
    });
}

void Librarian::editEffect(const Effect& next) {
    if (!next || !effect_ || next == effect_) return;
    effect_ = next;
    dirtyEffect_ = true;
    ++changes_;
}

void Librarian::createEffect() {
    if (!program_) return;
    ask(Loader::dirBank(kv::Effect_, 2, true), {sysex::EndOfBank}, [this](const std::vector<sysex::Answer>& answers) {
        int stored = 1;
        const auto taken = [&](int id) { return std::any_of(answers.begin(), answers.end(), [&](const auto& a) { return a.msg == sysex::Info && a.id == id; }); };
        while (stored < 128 && (prog::effectID(stored) < 200 || taken(prog::effectID(stored)))) ++stored;
        if (stored == 128 || prog::effectID(stored) > 299) return void(trouble_ = "There is no free number for an effect from 200 to 299.");
        const int hash = prog::effectHash(stored);
        const auto fresh = effect_ ? std::dynamic_pointer_cast<const kv::Plain>(effect_->withHash(hash)) : kv::effect::newEffect(hash, "New Effect");
        write(*fresh, [this, stored, fresh](bool good) {
            if (!good) return void(trouble_ = "The K2000 did not take the effect: its memory may be full.");
            useEffect(stored);
            effect_ = fresh;
            effectLoaded_ = stored;
            ++changes_;
        });
    });
}

int Librarian::freeId() const {
    for (int id = 200; id < 1000; ++id)
        if (!programs_.count(id)) return id;
    return 0;
}

void Librarian::saveAs(int id, const juce::String& name) {
    if (!program_ || id < 1 || id > 999) return;
    const auto copy = std::dynamic_pointer_cast<const kv::Program>(program_->withHash(kv::makeHash(id, kv::Program_))->withName(kv::cleanName(name.toStdString()).substr(0, 16)));
    write(*copy, [this, id, copy](bool good) {
        if (!good) trouble_ = "The K2000 did not take the program: its memory may be full.";
        else programs_[id] = {juce::String(copy->name), true}, select(id);
        ++changes_;
    });
}

void Librarian::rename(const juce::String& name) {
    if (program_ && name.trim().isNotEmpty())
        edit(std::dynamic_pointer_cast<const kv::Program>(program_->withName(kv::cleanName(name.trim().toStdString()).substr(0, 16))));
}

void Librarian::remove(int id) {
    ask(sysex::del(0, kv::makeHash(id, kv::Program_)), {sysex::Info, sysex::Dack, sysex::Dnak}, [this, id](const std::vector<sysex::Answer>&) {
        const auto& factory = processor_.factoryNames();
        const auto old = factory.find(id);
        if (old != factory.end() && processor_.os() != kNoSetup) programs_[id] = {old->second, false};
        else programs_.erase(id);
        if (id == selected_) loaded_ = 0;
        if (id == selected_ && !programs_.count(id) && !programs_.empty()) step(-1);
        ++changes_;
    });
}

void Librarian::create() {
    const int id = freeId();
    if (!id) return;
    // An oscillator, so that it sounds whatever samples there are.
    auto p = prog::setAlgorithm(prog::newProgram(id, "New Program"), 0, 8);
    for (const auto& b : prog::blocks(*p, 0))
        if (b.block == 1)
            for (int c : b.choices)
                if (prog::functionName(c) == "SAW") p = prog::setFunction(p, 0, 1, c);
    write(*p, [this, id, p](bool good) {
        if (good) programs_[id] = {juce::String(p->name), true}, select(id);
        else trouble_ = "The K2000 did not take the program: its memory may be full.";
        ++changes_;
    });
}

juce::String Librarian::exportProgram(const juce::File& file) {
    if (!program_) return "No program is loaded.";
    kv::Objects all{{program_->hash, program_}};
    if (effect_ && effect_->id() >= 200) all[effect_->hash] = effect_;
    try {
        const auto bytes = kv::writeFile(all);
        if (!file.replaceWithData(bytes.data(), bytes.size())) return "Could not write " + file.getFullPathName();
    } catch (const std::exception& e) { return juce::String(e.what()); }
    return {};
}

juce::String Librarian::importFile(const juce::File& file) {
    juce::MemoryBlock data;
    if (file.getSize() > 64 << 20 || !file.loadFileAsData(data)) return "Could not read " + file.getFullPathName();
    try {
        const auto krz = kv::readFile(static_cast<const uint8_t*>(data.getData()), data.getSize(), true);
        int programs = 0;
        for (const auto& [hash, o] : krz.objects) {
            if (o->type() == kv::Sample_) return "This file has samples of its own. Put it into the SCSI drive (drop it on the drive) and load it on the Disk page.";
            programs += o->type() == kv::Program_;
        }
        if (!programs) return "There are no programs in this file.";
        for (const auto& [hash, o] : krz.objects) write(*o);
        listed_ = false;
    } catch (const std::exception& e) { return juce::String(e.what()); }
    return {};
}
