#include "HeartRate/BleHeartRateSource.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Library/HeartRate/TestSupport/FakeBluez.hpp"
#include "Library/TestSupport/ChildProcess.hpp"
#include "Library/TestSupport/PrivateDbusBus.hpp"
#include "Utils/Log.hpp"

#include <chrono>
#include <cstdint>
#include <dbus/dbus-protocol.h>
#include <dbus/dbus.h>
#include <gtest/gtest.h>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{

constexpr const char* kStrap = "/org/bluez/hci0/dev_00_11_22_33_44_55";
constexpr const char* kStrapMeasurement =
    "/org/bluez/hci0/dev_00_11_22_33_44_55/service000c/char000d";

constexpr BleTimings kFastTimings{
    .poll = std::chrono::milliseconds(5),
    .retryWait = std::chrono::milliseconds(20),
    .maxConnectWait = std::chrono::milliseconds(80),
    .silenceLimit = std::chrono::milliseconds(300),
    .resolveTime = std::chrono::seconds(1),
    .resolvePoll = std::chrono::milliseconds(10),
    .callTimeout = std::chrono::milliseconds(300),
};

class LogRecorder
{
public:

    LogRecorder()
    {
        setLogHandler([this](LogLevel /*level*/, std::string_view message) -> void {
            const std::scoped_lock lock(mutex_);
            messages_.emplace_back(message);
        });
    }

    LogRecorder(const LogRecorder&) = delete;
    LogRecorder(LogRecorder&&) = delete;
    auto operator=(const LogRecorder&) -> LogRecorder& = delete;
    auto operator=(LogRecorder&&) -> LogRecorder& = delete;

    ~LogRecorder()
    {
        setLogHandler({});
    }

    [[nodiscard]] auto count(
        std::string_view text
    ) const -> int
    {
        const std::scoped_lock lock(mutex_);
        int found = 0;
        for (const auto& message : messages_)
        {
            found += message.contains(text) ? 1 : 0;
        }
        return found;
    }

    [[nodiscard]] auto waitFor(
        std::string_view text, int occurrences = 1
    ) const -> bool
    {
        return waitUntil([this, text, occurrences] -> bool { return count(text) >= occurrences; });
    }

private:

    mutable std::mutex mutex_;
    std::vector<std::string> messages_;
};

auto heartRateValue(
    std::uint8_t bpm
) -> std::vector<std::uint8_t>
{
    return {0x00, bpm};
}

auto valueWithIntervals(
    std::uint8_t bpm, std::uint16_t first, std::uint16_t second
) -> std::vector<std::uint8_t>
{
    return {
        0x10,
        bpm,
        static_cast<std::uint8_t>(first & 0xFFU),
        static_cast<std::uint8_t>(first >> 8U),
        static_cast<std::uint8_t>(second & 0xFFU),
        static_cast<std::uint8_t>(second >> 8U),
    };
}

class OtherProgram
{
public:

    explicit OtherProgram(
        const std::string& address
    )
        : connection_(dbus_connection_open_private(address.c_str(), nullptr))
    {
        if (connection_ != nullptr)
        {
            dbus_bus_register(connection_, nullptr);
        }
    }

    OtherProgram(const OtherProgram&) = delete;
    OtherProgram(OtherProgram&&) = delete;
    auto operator=(const OtherProgram&) -> OtherProgram& = delete;
    auto operator=(OtherProgram&&) -> OtherProgram& = delete;

    ~OtherProgram()
    {
        if (connection_ != nullptr)
        {
            dbus_connection_close(connection_);
            dbus_connection_unref(connection_);
        }
    }

    [[nodiscard]] auto ready() const -> bool
    {
        return connection_ != nullptr;
    }

    void sendEmpty(
        const std::string& client
    ) const
    {
        send(client, [](DBusMessageIter& /*arguments*/) -> void {});
    }

    void sendTexts(
        const std::string& client
    ) const
    {
        send(client, [](DBusMessageIter& arguments) -> void {
            for (const char* text : {"org.bluez.GattCharacteristic1", "not a dictionary"})
            {
                dbus_message_iter_append_basic(
                    &arguments, DBUS_TYPE_STRING, static_cast<const void*>(&text)
                );
            }
        });
    }

    void sendValue(
        const std::string& client, std::uint8_t bpm
    ) const
    {
        send(client, [bpm](DBusMessageIter& arguments) -> void {
            const char* interface = "org.bluez.GattCharacteristic1";
            const char* name = "Value";
            const std::vector<std::uint8_t> value = heartRateValue(bpm);
            const std::uint8_t* bytes = value.data();
            DBusMessageIter properties;
            DBusMessageIter entry;
            DBusMessageIter variant;
            DBusMessageIter array;
            DBusMessageIter invalidated;
            dbus_message_iter_append_basic(
                &arguments, DBUS_TYPE_STRING, static_cast<const void*>(&interface)
            );
            dbus_message_iter_open_container(&arguments, DBUS_TYPE_ARRAY, "{sv}", &properties);
            dbus_message_iter_open_container(&properties, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(
                &entry, DBUS_TYPE_STRING, static_cast<const void*>(&name)
            );
            dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "ay", &variant);
            dbus_message_iter_open_container(&variant, DBUS_TYPE_ARRAY, "y", &array);
            dbus_message_iter_append_fixed_array(
                &array,
                DBUS_TYPE_BYTE,
                static_cast<const void*>(&bytes),
                static_cast<int>(value.size())
            );
            dbus_message_iter_close_container(&variant, &array);
            dbus_message_iter_close_container(&entry, &variant);
            dbus_message_iter_close_container(&properties, &entry);
            dbus_message_iter_close_container(&arguments, &properties);
            dbus_message_iter_open_container(&arguments, DBUS_TYPE_ARRAY, "s", &invalidated);
            dbus_message_iter_close_container(&arguments, &invalidated);
        });
    }

private:

    template <typename Append>
    void send(
        const std::string& client, const Append& append
    ) const
    {
        DBusMessage* message =
            dbus_message_new_signal(kStrapMeasurement, FakeBluez::kProperties, "PropertiesChanged");
        dbus_message_set_destination(message, client.c_str());
        DBusMessageIter arguments;
        dbus_message_iter_init_append(message, &arguments);
        append(arguments);
        dbus_connection_send(connection_, message, nullptr);
        dbus_connection_flush(connection_);
        dbus_message_unref(message);
    }

    DBusConnection* connection_;
};

class BleHeartRateSourceTest : public ::testing::Test
{
protected:

    void SetUp() override
    {
        if (bus_.address().empty())
        {
            GTEST_SKIP() << "dbus-daemon is not installed";
        }
        bluez_ = std::make_unique<FakeBluez>(bus_.address());
        ASSERT_TRUE(bluez_->ready());
    }

    void addConnectedStrap()
    {
        bluez_->addAdapter();
        bluez_->addHeartRateDevice(kStrap, "Strap", true);
        bluez_->addMeasurement(kStrapMeasurement);
    }

    static auto waitForReading(
        const BleHeartRateSource& source, std::uint32_t bpm
    ) -> bool
    {
        return waitUntil([&source, bpm] -> bool {
            const auto result = source.read();
            return result.status == HeartRateStatus::Valid && result.bpm == bpm;
        });
    }

    auto streamUntilRead(
        const BleHeartRateSource& source, std::uint8_t bpm
    ) const -> bool
    {
        return waitUntil([this, &source, bpm] -> bool {
            bluez_->sendValue(kStrapMeasurement, heartRateValue(bpm));
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return source.read().bpm == bpm;
        });
    }

    LogRecorder log_;
    PrivateDbusBus bus_;
    std::unique_ptr<FakeBluez> bluez_;
};

} // namespace

TEST(
    BleHeartRateSourceWithoutBusTest, ReportsNoDataWithoutASystemBus
)
{
    const SocketDirectory directory;
    const SystemBusAddress systemBus("unix:path=" + (directory.path() / "missing").string());
    const LogRecorder log;

    const BleHeartRateSource source(kFastTimings);

    EXPECT_TRUE(log.waitFor("Bluetooth heart rate unavailable"));
    EXPECT_EQ(source.read().status, HeartRateStatus::NoData);
    EXPECT_FALSE(source.variability().has_value());
}

TEST_F(
    BleHeartRateSourceTest, ReportsAMissingAdapterOnceAndKeepsLooking
)
{
    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(waitUntil([this] -> bool { return bluez_->calls("GetManagedObjects") >= 3; }));
    EXPECT_EQ(log_.count("Bluetooth heart rate unavailable: no adapter"), 1);
    EXPECT_EQ(source.read().status, HeartRateStatus::NoData);
}

TEST_F(
    BleHeartRateSourceTest, ReportsAnObjectManagerError
)
{
    bluez_->failMethod("GetManagedObjects", "BlueZ is busy");

    const BleHeartRateSource source(kFastTimings);

    EXPECT_TRUE(log_.waitFor("Bluetooth heart rate unavailable: BlueZ is busy"));
}

TEST_F(
    BleHeartRateSourceTest, GivesUpOnACallWithoutReply
)
{
    bluez_->ignoreMethod("GetManagedObjects");

    const BleHeartRateSource source(kFastTimings);

    EXPECT_TRUE(log_.waitFor("GetManagedObjects got no reply"));
}

TEST_F(
    BleHeartRateSourceTest, WaitsForAHeartRateDevice
)
{
    bluez_->addAdapter();
    bluez_->setObject(
        "/org/bluez/hci0/dev_AA",
        FakeBluez::kDevice,
        {{"UUIDs", std::vector<std::string>{"0000180f-0000-1000-8000-00805f9b34fb"}},
         {"Alias", std::string("Headphones")}}
    );
    bluez_->setObject(
        "/org/bluez/hci0/dev_BB", FakeBluez::kDevice, {{"UUIDs", std::string("not a list")}}
    );

    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(waitUntil([this] -> bool { return bluez_->calls("GetManagedObjects") >= 3; }));
    EXPECT_EQ(bluez_->calls("Connect"), 0);
    EXPECT_EQ(source.read().status, HeartRateStatus::NoData);
}

TEST_F(
    BleHeartRateSourceTest, ReadsTheMeasurementsOfAConnectedStrap
)
{
    addConnectedStrap();
    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(streamUntilRead(source, 72));

    EXPECT_EQ(source.read().status, HeartRateStatus::Valid);
    EXPECT_FALSE(source.variability().has_value());
    EXPECT_EQ(bluez_->calls("Connect"), 0);
    EXPECT_GE(bluez_->calls("StartNotify"), 1);
}

TEST_F(
    BleHeartRateSourceTest, ReportsTheVariabilityOfTheRrIntervals
)
{
    addConnectedStrap();
    const BleHeartRateSource source(kFastTimings);
    ASSERT_TRUE(streamUntilRead(source, 61));

    for (int i = 0; i < 8; ++i)
    {
        bluez_->sendValue(kStrapMeasurement, valueWithIntervals(60, 1024, 1034));
    }

    ASSERT_TRUE(waitUntil([&source] -> bool { return source.variability().has_value(); }));
    EXPECT_NEAR(source.variability().value(), 10.0 / 1024.0 * 1000.0, 0.01);
}

TEST_F(
    BleHeartRateSourceTest, IgnoresSignalsThatCarryNoMeasurement
)
{
    addConnectedStrap();
    const BleHeartRateSource source(kFastTimings);
    ASSERT_TRUE(streamUntilRead(source, 64));

    bluez_->sendProperties(kStrapMeasurement, {{"Value", heartRateValue(90)}}, "Other");
    bluez_->sendProperties(kStrapMeasurement, {{"Notifying", true}});
    bluez_->sendProperties(kStrapMeasurement, {{"Value", std::string("not bytes")}});
    bluez_->sendValue(kStrapMeasurement, {});
    bluez_->sendValue(kStrapMeasurement, heartRateValue(0));
    bluez_->sendValue(kStrapMeasurement, heartRateValue(255));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_NE(source.read().bpm, 255U);
    bluez_->sendValue(kStrapMeasurement, heartRateValue(65));

    ASSERT_TRUE(waitForReading(source, 65));
    EXPECT_EQ(log_.count("Bluetooth heart rate lost"), 0);
}

TEST_F(
    BleHeartRateSourceTest, ReconnectsAfterTheStrapFallsSilent
)
{
    addConnectedStrap();
    const BleHeartRateSource source(kFastTimings);
    ASSERT_TRUE(streamUntilRead(source, 80));

    ASSERT_TRUE(log_.waitFor("Bluetooth heart rate lost: Strap"));
    EXPECT_TRUE(waitUntil([this] -> bool { return bluez_->calls("StopNotify") >= 1; }));
    EXPECT_TRUE(log_.waitFor("Bluetooth heart rate connected: Strap", 2));
}

TEST_F(
    BleHeartRateSourceTest, ConnectsADisconnectedStrapAndWaitsForItsServices
)
{
    bluez_->addAdapter();
    bluez_->addHeartRateDevice(kStrap, "Strap", false);
    bluez_->addMeasurementOnConnect(kStrapMeasurement);

    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(log_.waitFor("Bluetooth heart rate connected: Strap"));
    EXPECT_EQ(bluez_->calls("Connect"), 1);
    EXPECT_TRUE(streamUntilRead(source, 70));
}

TEST_F(
    BleHeartRateSourceTest, RetriesAFailedConnectionOnce
)
{
    bluez_->addAdapter();
    bluez_->addHeartRateDevice(kStrap, "Strap", false);
    bluez_->addMeasurement(kStrapMeasurement);
    bluez_->failMethod("Connect", "Page Timeout");

    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(waitUntil([this] -> bool { return bluez_->calls("Connect") >= 4; }));
    EXPECT_EQ(log_.count("Bluetooth heart rate: Strap: Page Timeout"), 1);
    bluez_->succeedMethod("Connect");
    EXPECT_TRUE(log_.waitFor("Bluetooth heart rate connected: Strap"));
}

TEST_F(
    BleHeartRateSourceTest, RetriesWhenNotificationsCannotStart
)
{
    addConnectedStrap();
    bluez_->failMethod("StartNotify", "Not permitted");

    const BleHeartRateSource source(kFastTimings);

    ASSERT_TRUE(waitUntil([this] -> bool { return bluez_->calls("StartNotify") >= 2; }));
    EXPECT_EQ(log_.count("Bluetooth heart rate connected"), 0);
}

TEST_F(
    BleHeartRateSourceTest, RetriesWhenTheMeasurementNeverAppears
)
{
    bluez_->addAdapter();
    bluez_->addHeartRateDevice(kStrap, "Strap", true);
    bluez_->addMeasurement("/org/bluez/hci0/dev_FF/service000c/char000d");
    BleTimings timings = kFastTimings;
    timings.resolveTime = std::chrono::milliseconds(30);

    const BleHeartRateSource source(timings);

    ASSERT_TRUE(waitUntil([this] -> bool { return bluez_->calls("GetManagedObjects") >= 20; }));
    EXPECT_EQ(bluez_->calls("StartNotify"), 0);
}

TEST_F(
    BleHeartRateSourceTest, PrefersTheConnectedStrap
)
{
    const std::string other = "/org/bluez/hci0/dev_00_00_00_00_00_01";
    bluez_->addAdapter();
    bluez_->addAdapter("/org/bluez/hci1");
    bluez_->addHeartRateDevice(other, "Watch", false);
    bluez_->addMeasurement(other + "/service000c/char000d");
    addConnectedStrap();
    bluez_->setObject(
        std::string(kStrap) + "/service000c/char000e",
        FakeBluez::kCharacteristic,
        {{"UUID", std::string("00002a38-0000-1000-8000-00805f9b34fb")}}
    );

    const BleHeartRateSource source(kFastTimings);

    EXPECT_TRUE(log_.waitFor("Bluetooth heart rate connected: Strap"));
    EXPECT_EQ(bluez_->calls("Connect"), 0);
}

TEST_F(
    BleHeartRateSourceTest, ReconnectsAfterTheSystemBusRestarts
)
{
    addConnectedStrap();
    const BleHeartRateSource source(kFastTimings);
    ASSERT_TRUE(streamUntilRead(source, 72));

    bluez_.reset();
    bus_.stop();
    ASSERT_TRUE(log_.waitFor("Bluetooth heart rate unavailable"));
    ASSERT_TRUE(bus_.start());
    bluez_ = std::make_unique<FakeBluez>(bus_.address());
    ASSERT_TRUE(bluez_->ready());
    addConnectedStrap();

    EXPECT_TRUE(streamUntilRead(source, 90));
}

TEST_F(
    BleHeartRateSourceTest, IgnoresSignalsSentByAnotherProgram
)
{
    addConnectedStrap();
    const OtherProgram other(bus_.address());
    ASSERT_TRUE(other.ready());
    const BleHeartRateSource source(kFastTimings);
    ASSERT_TRUE(streamUntilRead(source, 72));

    other.sendEmpty(bluez_->client());
    other.sendTexts(bluez_->client());
    other.sendValue(bluez_->client(), 199);
    bool forged = false;
    for (int i = 0; i < 20; ++i)
    {
        forged = forged || source.read().bpm == 199;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    EXPECT_FALSE(forged);
    EXPECT_TRUE(streamUntilRead(source, 80));
}
