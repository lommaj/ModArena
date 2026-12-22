#include "ArenaLanDiscovery.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace ArenaLanDiscovery
{
static FSocket* SendSocket = nullptr;
static FSocket* RecvSocket = nullptr;
static double LastBroadcastTime = -10.0;
static TArray<FArenaLanRoom> Discovered;

// A room bound to localhost cannot accept LAN guests. Do not send its
// name or settings to the network, or open a LAN listener on LocalSession.
static bool LocalOnly(const TCHAR* Command)
{
    FString Host;
    return FParse::Param(Command,TEXT("LocalSession")) ||
           FParse::Param(Command,TEXT("ArenaTest")) ||
           (FParse::Value(Command,TEXT("MULTIHOME="),Host) &&
            (Host.StartsWith(TEXT("127.")) || Host==TEXT("::1")));
}

FString SanitizeChat(const FString& Raw)
{
    FString Out;
    Out.Reserve(FMath::Min(120, Raw.Len()));
    for (TCHAR C : Raw)
    {
        if (C == TEXT('\r') || C == TEXT('\n') || C == TEXT('\t'))
        {
            Out.AppendChar(TEXT(' '));
            continue;
        }
        if (C >= 32 && C != 127)
        {
            Out.AppendChar(C);
            if (Out.Len() >= 120) break;
        }
    }
    Out.TrimStartAndEndInline();
    return Out;
}

FString EncodeBeacon(const FString& HostName, const FString& Map, const FString& Mode, int32 GamePort, int32 Players, int32 MaxPlayers)
{
    TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("game"), TEXT("ModArena"));
    Obj->SetStringField(TEXT("host"), SanitizeChat(HostName).Left(24));
    Obj->SetStringField(TEXT("map"), SanitizeChat(Map).Left(24));
    Obj->SetStringField(TEXT("mode"), SanitizeChat(Mode).Left(24));
    Obj->SetNumberField(TEXT("port"), FMath::Clamp(GamePort, 1024, 65535));
    Obj->SetNumberField(TEXT("players"), FMath::Clamp(Players, 0, 16));
    Obj->SetNumberField(TEXT("max"), FMath::Clamp(MaxPlayers, 1, 16));
    FString Out;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    FJsonSerializer::Serialize(Obj, Writer);
    return Out;
}

bool DecodeBeacon(const FString& Payload, const FString& SenderIp, double NowSeconds, FArenaLanRoom& OutRoom)
{
    if (Payload.IsEmpty() || Payload.Len() > 512 || SenderIp.IsEmpty()) return false;
    TSharedPtr<FJsonObject> Obj;
    auto Reader = TJsonReaderFactory<>::Create(Payload);
    if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid()) return false;
    FString Game;
    if (!Obj->TryGetStringField(TEXT("game"), Game) || Game != TEXT("ModArena")) return false;
    double PortNum = 0, PlayersNum = 1, MaxNum = 8;
    if (!Obj->TryGetNumberField(TEXT("port"), PortNum)) return false;
    const int32 Port = FMath::RoundToInt(PortNum);
    if (Port < 1024 || Port > 65535) return false;
    Obj->TryGetNumberField(TEXT("players"), PlayersNum);
    Obj->TryGetNumberField(TEXT("max"), MaxNum);
    FString Host, Map, Mode;
    Obj->TryGetStringField(TEXT("host"), Host);
    Obj->TryGetStringField(TEXT("map"), Map);
    Obj->TryGetStringField(TEXT("mode"), Mode);

    OutRoom.Port = Port;
    OutRoom.Address = FString::Printf(TEXT("%s:%d"), *SenderIp, Port);
    OutRoom.HostName = SanitizeChat(Host).Left(20);
    if (OutRoom.HostName.IsEmpty()) OutRoom.HostName = TEXT("Host");
    OutRoom.Map = SanitizeChat(Map).Left(20);
    if (OutRoom.Map.IsEmpty()) OutRoom.Map = TEXT("PumpHouse");
    OutRoom.Mode = SanitizeChat(Mode).Left(20);
    if (OutRoom.Mode.IsEmpty()) OutRoom.Mode = TEXT("DM");
    OutRoom.Players = FMath::Clamp(FMath::RoundToInt(PlayersNum), 0, 16);
    OutRoom.MaxPlayers = FMath::Clamp(FMath::RoundToInt(MaxNum), 1, 16);
    OutRoom.LastSeenSeconds = NowSeconds;
    return true;
}

FString LocalInviteAddress(int32 GamePort)
{
    const int32 SafePort = FMath::Clamp(GamePort, 1024, 65535);
    if (ISocketSubsystem* Sub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
    {
        bool bCanBindAll = false;
        TSharedRef<FInternetAddr> Local = Sub->GetLocalHostAddr(*GLog, bCanBindAll);
        const FString Ip = Local->ToString(false);
        if (!Ip.IsEmpty() && Ip != TEXT("0.0.0.0"))
        {
            return FString::Printf(TEXT("%s:%d"), *Ip, SafePort);
        }
    }
    return FString::Printf(TEXT("127.0.0.1:%d"), SafePort);
}

void BroadcastHost(const FString& HostName, const FString& Map, const FString& Mode, int32 GamePort, int32 Players, int32 MaxPlayers, double NowSeconds)
{
    if (LocalOnly(FCommandLine::Get()) || NowSeconds - LastBroadcastTime < 1.5) return;
    LastBroadcastTime = NowSeconds;

    ISocketSubsystem* Sub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!Sub) return;
    if (!SendSocket)
    {
        SendSocket = Sub->CreateSocket(NAME_DGram, TEXT("ModArenaLanSend"), false);
        if (SendSocket)
        {
            SendSocket->SetBroadcast(true);
            SendSocket->SetNonBlocking(true);
        }
    }
    if (!SendSocket) return;

    const FString Json = EncodeBeacon(HostName, Map, Mode, GamePort, Players, MaxPlayers);
    FTCHARToUTF8 Utf8(*Json);
    TSharedRef<FInternetAddr> Dest = Sub->CreateInternetAddr();
    bool bValid = false;
    Dest->SetIp(TEXT("255.255.255.255"), bValid);
    Dest->SetPort(DiscoveryPort);
    int32 Sent = 0;
    if (bValid)
    {
        SendSocket->SendTo(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Sent, *Dest);
    }
}

void PollRooms(double NowSeconds, TArray<FArenaLanRoom>& OutRooms)
{
    if (!LocalOnly(FCommandLine::Get()))
    {
        if (ISocketSubsystem* Sub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
        {
            if (!RecvSocket)
            {
                RecvSocket = Sub->CreateSocket(NAME_DGram, TEXT("ModArenaLanRecv"), false);
                if (RecvSocket)
                {
                    RecvSocket->SetReuseAddr(true);
                    RecvSocket->SetNonBlocking(true);
                    RecvSocket->SetBroadcast(true);
                    TSharedRef<FInternetAddr> BindAddr = Sub->CreateInternetAddr();
                    BindAddr->SetAnyAddress();
                    BindAddr->SetPort(DiscoveryPort);
                    if (!RecvSocket->Bind(*BindAddr))
                    {
                        Sub->DestroySocket(RecvSocket);
                        RecvSocket = nullptr;
                    }
                }
            }
            if (RecvSocket)
            {
                uint8 Buf[512];
                TSharedRef<FInternetAddr> From = Sub->CreateInternetAddr();
                int32 ReadBytes = 0;
                for (int32 Iter = 0; Iter < 16 && RecvSocket->RecvFrom(Buf, sizeof(Buf) - 1, ReadBytes, *From); ++Iter)
                {
                    if (ReadBytes <= 0) break;
                    Buf[ReadBytes] = 0;
                    const FString Payload = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Buf)));
                    const FString SenderIp = From->ToString(false);
                    FArenaLanRoom Room;
                    if (DecodeBeacon(Payload, SenderIp, NowSeconds, Room))
                    {
                        FArenaLanRoom* Existing = Discovered.FindByPredicate([&](const FArenaLanRoom& R) { return R.Address == Room.Address; });
                        if (Existing) *Existing = Room;
                        else if (Discovered.Num() < 8) Discovered.Add(Room);
                    }
                }
            }
        }
    }

    Discovered.RemoveAll([NowSeconds](const FArenaLanRoom& R) { return NowSeconds - R.LastSeenSeconds > 6.0; });
    OutRooms = Discovered;
}

void Shutdown()
{
    if (ISocketSubsystem* Sub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
    {
        if (SendSocket) { Sub->DestroySocket(SendSocket); SendSocket = nullptr; }
        if (RecvSocket) { Sub->DestroySocket(RecvSocket); RecvSocket = nullptr; }
    }
    Discovered.Reset();
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaChatAndLanTest, "ModArena.Net.ChatAndLanDiscovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaChatAndLanTest::RunTest(const FString&)
{
    TestTrue(TEXT("Local session skips all LAN discovery"), ArenaLanDiscovery::LocalOnly(TEXT("-LocalSession")));
    TestTrue(TEXT("Loopback host skips LAN discovery"), ArenaLanDiscovery::LocalOnly(TEXT("-MULTIHOME=127.0.0.1 -port=17866")));
    TestTrue(TEXT("Offline tests skip LAN discovery"), ArenaLanDiscovery::LocalOnly(TEXT("-ArenaTest")));
    TestFalse(TEXT("Separate LAN client still supports discovery"), ArenaLanDiscovery::LocalOnly(TEXT("-PrivateClient")));
    // 1. Chat sanitization strips control chars, converts newlines to spaces, trims, and caps at 120 chars.
    TestEqual(TEXT("Sanitize trims and strips newlines"),
        ArenaLanDiscovery::SanitizeChat(TEXT("  GG\n\twell\x07 played!  ")), FString(TEXT("GG  well played!")));
    const FString LongMsg = FString::ChrN(200, TEXT('A'));
    TestEqual(TEXT("Sanitize caps at 120 chars"), ArenaLanDiscovery::SanitizeChat(LongMsg).Len(), 120);

    // 2. LAN beacon encode/decode round-trip.
    const FString Json = ArenaLanDiscovery::EncodeBeacon(TEXT("John"), TEXT("Orbital"), TEXT("INSTAFREEZECTF"), 17866, 3, 8);
    FArenaLanRoom Room;
    TestTrue(TEXT("Decode valid LAN beacon"), ArenaLanDiscovery::DecodeBeacon(Json, TEXT("192.168.1.42"), 100.0, Room));
    TestEqual(TEXT("Decoded address"), Room.Address, FString(TEXT("192.168.1.42:17866")));
    TestEqual(TEXT("Decoded host"), Room.HostName, FString(TEXT("John")));
    TestEqual(TEXT("Decoded map"), Room.Map, FString(TEXT("Orbital")));
    TestEqual(TEXT("Decoded mode"), Room.Mode, FString(TEXT("INSTAFREEZECTF")));
    TestEqual(TEXT("Decoded players"), Room.Players, 3);

    // 3. Reject foreign or malformed beacons.
    FArenaLanRoom Bad;
    TestFalse(TEXT("Reject non-ModArena beacon"), ArenaLanDiscovery::DecodeBeacon(TEXT("{\"game\":\"Other\",\"port\":17866}"), TEXT("10.0.0.2"), 100.0, Bad));
    TestFalse(TEXT("Reject invalid port"), ArenaLanDiscovery::DecodeBeacon(TEXT("{\"game\":\"ModArena\",\"port\":80}"), TEXT("10.0.0.2"), 100.0, Bad));
    TestFalse(TEXT("Reject garbage"), ArenaLanDiscovery::DecodeBeacon(TEXT("not json"), TEXT("10.0.0.2"), 100.0, Bad));
    return !HasAnyErrors();
}
#endif
