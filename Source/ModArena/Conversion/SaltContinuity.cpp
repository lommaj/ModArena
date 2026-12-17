#include "SaltContinuity.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

// OpenSSL's UI typedef conflicts with the engine's UI namespace.
#pragma push_macro("UI")
#undef UI
#define UI UI_ST
THIRD_PARTY_INCLUDES_START
#include <openssl/evp.h>
#include <openssl/rand.h>
THIRD_PARTY_INCLUDES_END
#pragma pop_macro("UI")

namespace SaltContinuity
{
namespace
{
// Protocol v1 signs the ASCII domain without its terminator followed by
// room and nonce, each written as four big-endian A, B, C, D words.
constexpr char SaltDomain[]="ModArena/Salt/Continuity/Ed25519/v1";
struct FSaltMessage
{
    uint8 Bytes[sizeof(SaltDomain)-1+32];

    FSaltMessage(const FGuid& Room,const FGuid& Nonce)
    {
        FMemory::Memcpy(Bytes,SaltDomain,sizeof(SaltDomain)-1);
        uint8* Cursor=Bytes+sizeof(SaltDomain)-1;
        for(const FGuid* Id : {&Room,&Nonce}){
            for(int32 Index=0;Index<4;++Index){
                const uint32 Word=(*Id)[Index];
                *Cursor++=uint8(Word>>24);
                *Cursor++=uint8(Word>>16);
                *Cursor++=uint8(Word>>8);
                *Cursor++=uint8(Word);
            }
        }
    }
};

// The raw-key constructor accepts arbitrary 32-byte strings. Reject aliases
// and all points of order dividing eight before EVP verifies the signature.
// Point encoding stores y little-endian and the sign of x in the high bit.
bool AcceptSaltPoint(TConstArrayView<uint8> PublicKey)
{
    if(PublicKey.Num()!=PublicKeyBytes) return false;
    uint8 Y[PublicKeyBytes];
    FMemory::Memcpy(Y,PublicKey.GetData(),sizeof(Y));
    Y[31]&=0x7f;
    // y = 0, 1, p-1 and noncanonical values >= p, where p = 2^255-19.
    bool Low=Y[31]==0,High=Y[31]==0x7f;
    for(int32 I=1;I<31;++I){
        Low=Low && Y[I]==0;
        High=High && Y[I]==0xff;
    }
    if((Low && Y[0]<=1) || (High && Y[0]>=0xec)) return false;
    // The two order-eight y coordinates solve d*y^4 + 2*y^2 - 1 = 0
    // for the Ed25519 curve coefficient d, since doubling gives y = 0.
    constexpr uint8 OrderEight[][PublicKeyBytes]={
        {0x26,0xe8,0x95,0x8f,0xc2,0xb2,0x27,0xb0,0x45,0xc3,0xf4,0x89,0xf2,0xef,0x98,0xf0,
         0xd5,0xdf,0xac,0x05,0xd3,0xc6,0x33,0x39,0xb1,0x38,0x02,0x88,0x6d,0x53,0xfc,0x05},
        {0xc7,0x17,0x6a,0x70,0x3d,0x4d,0xd8,0x4f,0xba,0x3c,0x0b,0x76,0x0d,0x10,0x67,0x0f,
         0x2a,0x20,0x53,0xfa,0x2c,0x39,0xcc,0xc6,0x4e,0xc7,0xfd,0x77,0x92,0xac,0x03,0x7a}
    };
    for(const auto& Point : OrderEight)
        if(FMemory::Memcmp(Y,Point,sizeof(Y))==0) return false;
    return true;
}
}

bool NewChallenge(FGuid& OutNonce)
{
    OutNonce.Invalidate();
    uint32 Words[4];
    if(RAND_bytes(reinterpret_cast<unsigned char*>(Words),sizeof(Words))!=1) return false;
    OutNonce=FGuid(Words[0],Words[1],Words[2],Words[3]);
    return OutNonce.IsValid();
}

struct FKeyPair::FState
{
    FGuid Room;
    EVP_PKEY* Key=nullptr;
    ~FState(){EVP_PKEY_free(Key);}
};

FKeyPair::FKeyPair()=default;
FKeyPair::~FKeyPair()=default;
FKeyPair::FKeyPair(FKeyPair&&) noexcept=default;
FKeyPair& FKeyPair::operator=(FKeyPair&&) noexcept=default;

void FKeyPair::Clear()
{
    State.Reset();
}

bool FKeyPair::Generate(const FGuid& Room)
{
    Clear();
    if(!Room.IsValid()) return false;
    EVP_PKEY_CTX* Context=EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519,nullptr);
    if(!Context) return false;
    // Only the provider owns the private bytes. There is no seed export.
    auto Fresh=MakeUnique<FState>();
    const bool Ok=EVP_PKEY_keygen_init(Context)==1 && EVP_PKEY_keygen(Context,&Fresh->Key)==1;
    EVP_PKEY_CTX_free(Context);
    if(!Ok || !Fresh->Key) return false;
    Fresh->Room=Room;
    State=MoveTemp(Fresh);
    return true;
}

bool FKeyPair::IsValidFor(const FGuid& Room) const
{
    return State && State->Room==Room;
}

bool FKeyPair::GetPublicKey(TArray<uint8>& OutPublicKey) const
{
    OutPublicKey.Reset();
    if(!State) return false;
    uint8 Bytes[PublicKeyBytes];
    size_t Size=sizeof(Bytes);
    if(EVP_PKEY_get_raw_public_key(State->Key,Bytes,&Size)!=1 || Size!=sizeof(Bytes)) return false;
    OutPublicKey.Append(Bytes,PublicKeyBytes);
    return true;
}

bool FKeyPair::Sign(const FGuid& Room,const FGuid& Nonce,TArray<uint8>& OutSignature) const
{
    OutSignature.Reset();
    if(!IsValidFor(Room) || !Nonce.IsValid()) return false;
    const FSaltMessage Message(Room,Nonce);
    EVP_MD_CTX* Context=EVP_MD_CTX_new();
    if(!Context) return false;
    uint8 Bytes[SignatureBytes];
    size_t Size=sizeof(Bytes);
    const bool Ok=EVP_DigestSignInit(Context,nullptr,nullptr,nullptr,State->Key)==1 &&
        EVP_DigestSign(Context,Bytes,&Size,Message.Bytes,sizeof(Message.Bytes))==1;
    EVP_MD_CTX_free(Context);
    if(!Ok || Size!=sizeof(Bytes)) return false;
    OutSignature.Append(Bytes,SignatureBytes);
    return true;
}

bool Verify(const FGuid& Room,const FGuid& Nonce,TConstArrayView<uint8> PublicKey,
            TConstArrayView<uint8> Signature)
{
    if(!Room.IsValid() || !Nonce.IsValid() || Signature.Num()!=SignatureBytes ||
       !AcceptSaltPoint(PublicKey)) return false;
    EVP_PKEY* Key=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,PublicKey.GetData(),PublicKeyBytes);
    if(!Key) return false;
    EVP_MD_CTX* Context=EVP_MD_CTX_new();
    const FSaltMessage Message(Room,Nonce);
    const bool Ok=Context && EVP_DigestVerifyInit(Context,nullptr,nullptr,nullptr,Key)==1 &&
        EVP_DigestVerify(Context,Signature.GetData(),SignatureBytes,Message.Bytes,sizeof(Message.Bytes))==1;
    EVP_MD_CTX_free(Context);
    EVP_PKEY_free(Key);
    return Ok;
}
} // namespace SaltContinuity

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltContinuityTest,"ModArena.Salt.Continuity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|
    EAutomationTestFlags::ServerContext|EAutomationTestFlags::EngineFilter)

bool FSaltContinuityTest::RunTest(const FString&)
{
    using namespace SaltContinuity;
    const FGuid Room(0x00010203,0x04050607,0x08090a0b,0x0c0d0e0f);
    const FGuid OtherRoom(0x10111213,0x14151617,0x18191a1b,0x1c1d1e1f);
    const FSaltMessage Encoded(Room,OtherRoom);
    constexpr char DomainV1[]="ModArena/Salt/Continuity/Ed25519/v1";
    bool Canonical=sizeof(Encoded.Bytes)==sizeof(DomainV1)-1+32 &&
                   FMemory::Memcmp(Encoded.Bytes,DomainV1,sizeof(DomainV1)-1)==0;
    for(int32 I=0;Canonical && I<32;++I)
        Canonical=Encoded.Bytes[sizeof(DomainV1)-1+I]==I;
    TestTrue(TEXT("Domain and GUID byte order"),Canonical);

    FGuid Nonce,Fresh;
    if(!TestTrue(TEXT("Fresh challenges"),NewChallenge(Nonce) && NewChallenge(Fresh) &&
                 Nonce.IsValid() && Fresh.IsValid() && Nonce!=Fresh)) return false;

    SaltContinuity::FKeyPair A,B;
    TArray<uint8> PublicA,PublicB,Proof;
    TestFalse(TEXT("Uninitialized key"),A.IsValidFor(Room));
    TestFalse(TEXT("Empty room"),A.Generate(FGuid{}));
    if(!TestTrue(TEXT("Two independent keys"),A.Generate(Room) && B.Generate(Room) &&
                 A.GetPublicKey(PublicA) && B.GetPublicKey(PublicB) && PublicA!=PublicB &&
                 PublicA.Num()==PublicKeyBytes && PublicB.Num()==PublicKeyBytes)) return false;
    TestTrue(TEXT("Only the enrolled room"),A.IsValidFor(Room) && !A.IsValidFor(OtherRoom));
    if(!TestTrue(TEXT("Sign"),A.Sign(Room,Nonce,Proof) && Proof.Num()==SignatureBytes)) return false;
    TestTrue(TEXT("Accept enrolled key"),Verify(Room,Nonce,PublicA,Proof));
    TestFalse(TEXT("Other public key"),Verify(Room,Nonce,PublicB,Proof));
    TestFalse(TEXT("Different room"),Verify(OtherRoom,Nonce,PublicA,Proof));
    TestFalse(TEXT("Replay against next challenge"),Verify(Room,Fresh,PublicA,Proof));
    TestFalse(TEXT("Zero nonce"),Verify(Room,FGuid{},PublicA,Proof));
    TestFalse(TEXT("Zero room"),Verify(FGuid{},Nonce,PublicA,Proof));

    TArray<uint8> Altered=Proof;
    Altered[0]^=1;
    TestFalse(TEXT("Tampered signature point"),Verify(Room,Nonce,PublicA,Altered));
    Altered=Proof;
    Altered.Last()^=1;
    TestFalse(TEXT("Tampered signature scalar"),Verify(Room,Nonce,PublicA,Altered));
    Altered=PublicA;
    Altered.Last()^=0x80;
    TestFalse(TEXT("Tampered public key"),Verify(Room,Nonce,Altered,Proof));
    for(const int32 Length : {0,PublicKeyBytes-1,PublicKeyBytes+1}){
        Altered=PublicA;
        Altered.SetNumZeroed(Length);
        TestFalse(TEXT("Wrong public key size"),Verify(Room,Nonce,Altered,Proof));
    }
    for(const int32 Length : {0,SignatureBytes-1,SignatureBytes+1}){
        Altered=Proof;
        Altered.SetNumZeroed(Length);
        TestFalse(TEXT("Wrong signature size"),Verify(Room,Nonce,PublicA,Altered));
    }
    Altered.Init(0,PublicKeyBytes);
    TestFalse(TEXT("Zero key"),AcceptSaltPoint(Altered));
    Altered[0]=1;
    TestFalse(TEXT("Identity key"),AcceptSaltPoint(Altered));
    Altered.Init(0xff,PublicKeyBytes);
    TestFalse(TEXT("Noncanonical point"),AcceptSaltPoint(Altered));

    TestTrue(TEXT("Refuse to sign for another room"),!A.Sign(OtherRoom,Nonce,Altered) && Altered.IsEmpty());
    Altered=Proof;
    TestTrue(TEXT("Refuse to sign an empty challenge"),!A.Sign(Room,FGuid{},Altered) && Altered.IsEmpty());
    SaltContinuity::FKeyPair Moved=MoveTemp(A);
    TestTrue(TEXT("Single owner after move"),!A.IsValidFor(Room) && Moved.Sign(Room,Fresh,Altered) &&
             Verify(Room,Fresh,PublicA,Altered));
    Moved.Clear();
    Moved.Clear();
    TestTrue(TEXT("No key after clear"),!Moved.IsValidFor(Room) && !Moved.GetPublicKey(Altered) && Altered.IsEmpty());
    Altered=Proof;
    TestTrue(TEXT("No signing after clear"),!Moved.Sign(Room,Nonce,Altered) && Altered.IsEmpty());
    TestTrue(TEXT("New enrollment rotates the key"),B.Generate(Room) && B.GetPublicKey(Altered) &&
             Altered!=PublicB && Altered!=PublicA && !Verify(Room,Nonce,Altered,Proof));
    TestTrue(TEXT("Failed replacement discards old room"),!B.Generate(FGuid{}) && !B.IsValidFor(Room));
    return true;
}
#endif
