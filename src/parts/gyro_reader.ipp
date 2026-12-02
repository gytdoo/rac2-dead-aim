// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the controller's
// gyro, read from its raw reports beside the game (desktop Linux).

// ---------------------------------------------------------------------------------------------
// The gyro (a controller's, read from its raw reports beside the game; Linux)
// ---------------------------------------------------------------------------------------------
//
// OpenRAC gives mods no gyro, so the mod reads the controller itself, the way OpenRAC's own gyro
// does: the reports of every controller whose gyro SDL 3.4.18 (the SDL OpenRAC is built with) reads
// by a plain layout (gyro_hid.hpp: DualSense, DualShock 4, Switch Pro, Joy-Con, Steam Deck, the
// HORIPAD for Steam), through OpenRAC's own filter (gyro_aim.hpp, its port/platform/gyro.cpp). It
// serves OpenRAC's gyro settings on the boom (which throws OpenRAC's own turn away), and the mod's
// own gyro on older OpenRAC builds.
//
// The nodes are opened read-only: no command is sent to a controller. Linux's own drivers turn the
// motion of Sony's and Nintendo's pads on when they connect (hid-playstation reads a DualShock 4's
// calibration, which brings its full reports over Bluetooth; hid-nintendo turns a Switch pad's IMU
// on); the Steam Deck sends it anyway. Third-party Switch pads get theirs only from OpenRAC's SDL,
// while OpenRAC's gyro is on. The one request beyond the reports is a PlayStation pad's calibration
// (a feature report SDL and hid-playstation read too), once, at open.

class GyroDevice {
public:
    // Reads every controller's reports, the one in use through the filter (with `options`); the
    // turn gathered since the last call (yaw > 0 left, pitch > 0 up, radians, the sensitivity in
    // it). False while no controller sends motion.
    bool poll(openrac::Mod& mod, const gyro::GyroOptions& options, float& yaw, float& pitch) {
        yaw = pitch = 0.0f;
#if DEAD_AIM_GYRO_READER
#ifdef DEAD_AIM_TEST_NO_READER
        return false;  // (a test build: as on Windows and macOS)
#endif
        const auto now = std::chrono::steady_clock::now();
        if (now - last_scan_ >= std::chrono::seconds(2)) {
            last_scan_ = now;
            scan(mod);
        }
        aim_.set_options(options);
        bool motion = false;
        std::uint8_t buffer[128];
        for (std::size_t i = 0; i < nodes_.size();) {
            Node& n = nodes_[i];
            bool gone = false;
            for (int k = 0; k < 64; ++k) {
                const ssize_t got = ::read(n.fd, buffer, sizeof buffer);
                if (got < 0) {
                    gone = errno != EAGAIN && errno != EWOULDBLOCK;
                    break;
                }
                const gyro::Report r = gyro::parse_report(n.link, n.stream, buffer, static_cast<int>(got), now_ns());
                if (!r.ok) continue;
                // The controller in use (OpenRAC aims with player 1's): the one whose buttons last
                // changed, or the first to send motion. A pair of Joy-Cons aims with the right's.
                const bool pressed = r.buttons != n.buttons;
                n.buttons = r.buttons;
                if ((pressed && r.buttons != 0) || (active_ < 0 && r.count > 0)) use(aiming_node(i));
                if (static_cast<int>(i) != active_ || !r.primary) continue;
                const std::uint16_t partner = left_buttons();
                for (int j = 0; j < r.count; ++j) {
                    const gyro::Sample& m = r.samples[j];
                    aim_.button(((m.buttons | partner) & gyro::button_bit(options.button)) != 0);
                    aim_.gyro(m.gyro, m.ns);
                    aim_.accel(m.accel);
                    motion = true;
                }
            }
            if (gone) {
                mod.warn(std::string("gyro: the ") + n.device->name + " went (" + std::strerror(errno) + ")");
                drop(i);
                continue;
            }
            ++i;
        }
        aim_.take(yaw, pitch);
        if (motion && !told_motion_) {
            mod.info(std::string("gyro: motion from the ") + nodes_[static_cast<std::size_t>(active_)].device->name);
            told_motion_ = true;
        }
        if (aim_.calibrated() && !told_settled_) {
            mod.info("gyro: calibrated (it keeps learning its rest whenever the controller is held steady)");
            told_settled_ = true;
        }
        return motion;
#else
        (void)mod; (void)options;
        return false;
#endif
    }

    // For the menu (older OpenRAC): the controller in use, and its rest learnt.
    const char* name() const {
#if DEAD_AIM_GYRO_READER
        return active_ >= 0 ? nodes_[static_cast<std::size_t>(active_)].device->name : nullptr;
#else
        return nullptr;
#endif
    }
    bool calibrated() const { return aim_.calibrated(); }

    // Every node let go (no gyro wanted); the next poll looks for them again.
    void close() {
#if DEAD_AIM_GYRO_READER
        while (!nodes_.empty()) drop(nodes_.size() - 1);
        last_scan_ = {};
#endif
    }

private:
#if DEAD_AIM_GYRO_READER
    struct Node {
        std::string name;  // hidrawN
        int fd = -1;
        const gyro::Device* device = nullptr;
        int interface_number = -1;
        gyro::Link link;
        gyro::Stream stream;
        std::uint16_t buttons = 0;
    };

    static std::uint64_t now_ns() {
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }

    static std::string read_line(const std::string& path, const char* key) {
        std::string value;
        if (FILE* f = std::fopen(path.c_str(), "r")) {
            char line[256];
            while (std::fgets(line, sizeof line, f) != nullptr) {
                if (key == nullptr || std::strncmp(line, key, std::strlen(key)) == 0) {
                    value = line + (key != nullptr ? std::strlen(key) : 0);
                    while (!value.empty() && (value.back() == '\n' || value.back() == '\r')) value.pop_back();
                    break;
                }
            }
            std::fclose(f);
        }
        return value;
    }

    // Opens each hidraw node of a controller in the table not open yet (a Steam Deck has several:
    // its parser takes only the controller's reports), and pairs the Joy-Cons as SDL does: a left
    // and a right both there make a pair.
    void scan(openrac::Mod& mod) {
        DIR* dir = ::opendir("/sys/class/hidraw");
        if (dir == nullptr) return;
        while (const dirent* e = ::readdir(dir)) {
            const std::string name = e->d_name;
            if (name.rfind("hidraw", 0) != 0) continue;
            if (std::any_of(nodes_.begin(), nodes_.end(), [&](const Node& n) { return n.name == name; })) continue;
            const std::string sys = "/sys/class/hidraw/" + name + "/device";
            // HID_ID=bus:vendor:product, in hex: bus 0003 USB, 0005 Bluetooth.
            unsigned bus = 0, vendor = 0, product = 0;
            if (std::sscanf(read_line(sys + "/uevent", "HID_ID=").c_str(), "%x:%x:%x", &bus, &vendor, &product) != 3) continue;
            const gyro::Device* device = gyro::find_device(static_cast<std::uint16_t>(vendor), static_cast<std::uint16_t>(product));
            if (device == nullptr) continue;
            const std::string node = "/dev/" + name;
            const int fd = ::open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) {
                if (!told_denied_) {
                    mod.warn(std::string("gyro: a ") + device->name + " is at " + node + " but it cannot be read ("
                             + std::strerror(errno) + "); Steam's controller rules (steam-devices) or a udev rule give access to it");
                    told_denied_ = true;
                }
                continue;
            }
            Node n;
            n.name = name;
            n.fd = fd;
            n.device = device;
            // The USB interface (the charging grip has one per Joy-Con): the parent of the HID device.
            const std::string iface = read_line(sys + "/../bInterfaceNumber", nullptr);
            n.interface_number = iface.empty() ? -1 : static_cast<int>(std::strtol(iface.c_str(), nullptr, 16));
            n.link = gyro::link_for(*device, n.interface_number);
            n.link.calibration = calibration(fd, *device, bus == 0x0005);
            mod.info(std::string("gyro: ") + device->name + " at " + node + (n.link.calibration ? " (calibrated by the pad)" : ""));
            nodes_.push_back(std::move(n));
        }
        ::closedir(dir);
        pair_joycons();
    }

    // A PlayStation pad's calibration (feature report 0x05 of a DualSense; a DualShock 4's 0x02 on
    // USB and through Sony's adapter, 0x05 over Bluetooth), as SDL reads it; none for the others
    // (SDL's fallback scale).
    static std::optional<gyro::ImuCalibration> calibration(int fd, const gyro::Device& device, bool bluetooth) {
        std::uint8_t buffer[64] = {};
        const auto feature = [&](std::uint8_t id) {
            buffer[0] = id;
            return ::ioctl(fd, HIDIOCGFEATURE(sizeof buffer), buffer);
        };
        if (device.family == gyro::Family::DualSense) {
            const int got = feature(0x05);
            return got > 0 ? gyro::dualsense_calibration(buffer, got) : std::nullopt;
        }
        if (device.family == gyro::Family::DualShock4) {
            const bool adapter = device.product == 0x0BA0;
            const int got = feature(bluetooth && !adapter ? 0x05 : 0x02);
            return got > 0 ? gyro::dualshock4_calibration(buffer, got, bluetooth || adapter) : std::nullopt;
        }
        return std::nullopt;
    }

    bool joycon(const Node& n, gyro::JoyConSide side) const {
        return n.device->family == gyro::Family::JoyCon && n.link.side == side;
    }

    void pair_joycons() {
        const auto any = [&](gyro::JoyConSide side) {
            return std::any_of(nodes_.begin(), nodes_.end(), [&](const Node& n) { return joycon(n, side); });
        };
        const bool paired = any(gyro::JoyConSide::Left) && any(gyro::JoyConSide::Right);
        for (Node& n : nodes_) {
            if (n.device->family == gyro::Family::JoyCon && n.link.paired != paired) {
                n.link.paired = paired;
                n.stream = {};
            }
        }
    }

    // The node that aims for node i: itself, or for the left Joy-Con of a pair, the right one.
    int aiming_node(std::size_t i) const {
        const Node& n = nodes_[i];
        if (n.link.paired && joycon(n, gyro::JoyConSide::Left)) {
            for (std::size_t j = 0; j < nodes_.size(); ++j) {
                if (joycon(nodes_[j], gyro::JoyConSide::Right)) return static_cast<int>(j);
            }
        }
        return static_cast<int>(i);
    }

    // A pair's left Joy-Con's buttons, for the gyro button on the right one's samples.
    std::uint16_t left_buttons() const {
        if (active_ < 0 || !nodes_[static_cast<std::size_t>(active_)].link.paired) return 0;
        for (const Node& n : nodes_) {
            if (joycon(n, gyro::JoyConSide::Left)) return n.buttons;
        }
        return 0;
    }

    // Another controller in use: the filter starts over (its rest, its smoothing), as OpenRAC's
    // does for a new controller.
    void use(int node) {
        if (node == active_) return;
        active_ = node;
        aim_.reset();
        told_motion_ = told_settled_ = false;
    }

    void drop(std::size_t i) {
        ::close(nodes_[i].fd);
        nodes_.erase(nodes_.begin() + static_cast<std::ptrdiff_t>(i));
        if (active_ == static_cast<int>(i)) {
            active_ = -1;
            aim_.reset();
            told_motion_ = told_settled_ = false;
        } else if (active_ > static_cast<int>(i)) {
            --active_;
        }
        pair_joycons();
    }

    std::vector<Node> nodes_;
    int active_ = -1;
    std::chrono::steady_clock::time_point last_scan_{};
    bool told_denied_ = false, told_motion_ = false, told_settled_ = false;
#endif
    gyro::GyroAim aim_;
};

GyroDevice g_gyro;
