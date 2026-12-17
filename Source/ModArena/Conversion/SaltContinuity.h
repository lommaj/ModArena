#pragma once

#include "CoreMinimal.h"

namespace SaltContinuity
{
    inline constexpr int32 PublicKeyBytes=32;
    inline constexpr int32 SignatureBytes=64;

    // Generate room IDs and one-use server challenges. Failure invalidates OutNonce.
    bool NewChallenge(FGuid& OutNonce);

    // One owning client's in-memory key for one room. Keep on the game thread
    // across transient disconnects and clear on leaving or replacing the room.
    class FKeyPair final
    {
    public:
        FKeyPair();
        ~FKeyPair();
        FKeyPair(const FKeyPair&)=delete;
        FKeyPair& operator=(const FKeyPair&)=delete;
        FKeyPair(FKeyPair&&) noexcept;
        FKeyPair& operator=(FKeyPair&&) noexcept;

        // Always replaces the previous key, even for the same room. Check
        // IsValidFor before reconnecting. Failed operations leave empty outputs.
        bool Generate(const FGuid& Room);
        bool IsValidFor(const FGuid& Room) const;
        bool GetPublicKey(TArray<uint8>& OutPublicKey) const;
        bool Sign(const FGuid& Room,const FGuid& Nonce,TArray<uint8>& OutSignature) const;
        void Clear();

    private:
        struct FState;
        TUniquePtr<FState> State;
    };

    // Stateless. The server supplies its own room, consumes a fresh challenge
    // for this connection, and checks the public key enrolled for this seat.
    // Accepting a replacement key from the reconnect response defeats continuity.
    bool Verify(const FGuid& Room,const FGuid& Nonce,TConstArrayView<uint8> PublicKey,
                TConstArrayView<uint8> Signature);
}
