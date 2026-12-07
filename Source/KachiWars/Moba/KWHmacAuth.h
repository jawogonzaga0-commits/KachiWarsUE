// Kachi Wars — Self-contained FIPS-180-4 SHA-256 & RFC-2104 HMAC-SHA256 match token verifier.
// Header-only, zero external dependencies (identical on Win64, Linux Dedicated Server, and UE 5.9 Wasm).
//
// Token contract (shared byte-for-byte with Tools/OnlineServer/server.mjs):
//   Token format:       <expUnixSec>.<64-char-lowercase-hmac-hex>
//   Canonical payload:  <matchId>|<playerId>|<heroId>|<team>|<expUnixSec>  (UTF-8)
//   Grace window:       rejects when expUnixSec + 30 < NowUnixSec
#pragma once

#include "CoreMinimal.h"
#include "Containers/StringConv.h"

namespace KWHmacAuth
{
	namespace Detail
	{
		static FORCEINLINE uint32 RotateRight32(uint32 Value, uint32 Bits)
		{
			return (Value >> Bits) | (Value << (32u - Bits));
		}

		struct FSha256Context
		{
			uint32 State[8];
			uint64 TotalBytes = 0;
			uint8 Block[64];
			size_t BlockLen = 0;

			FSha256Context()
			{
				Reset();
			}

			void Reset()
			{
				State[0] = 0x6a09e667u;
				State[1] = 0xbb67ae85u;
				State[2] = 0x3c6ef372u;
				State[3] = 0xa54ff53au;
				State[4] = 0x510e527fu;
				State[5] = 0x9b05688cu;
				State[6] = 0x1f83d9abu;
				State[7] = 0x5be0cd19u;
				TotalBytes = 0;
				BlockLen = 0;
				FMemory::Memzero(Block, sizeof(Block));
			}

			void TransformBlock(const uint8 Chunk[64])
			{
				static constexpr uint32 RoundK[64] = {
					0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
					0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
					0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
					0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
					0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
					0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
					0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
					0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
				};

				uint32 W[64];
				for (int32 WordIdx = 0; WordIdx < 16; ++WordIdx)
				{
					const int32 ByteIdx = WordIdx * 4;
					W[WordIdx] = (static_cast<uint32>(Chunk[ByteIdx]) << 24)
						| (static_cast<uint32>(Chunk[ByteIdx + 1]) << 16)
						| (static_cast<uint32>(Chunk[ByteIdx + 2]) << 8)
						| static_cast<uint32>(Chunk[ByteIdx + 3]);
				}
				for (int32 WordIdx = 16; WordIdx < 64; ++WordIdx)
				{
					const uint32 S0 = RotateRight32(W[WordIdx - 15], 7u) ^ RotateRight32(W[WordIdx - 15], 18u) ^ (W[WordIdx - 15] >> 3);
					const uint32 S1 = RotateRight32(W[WordIdx - 2], 17u) ^ RotateRight32(W[WordIdx - 2], 19u) ^ (W[WordIdx - 2] >> 10);
					W[WordIdx] = W[WordIdx - 16] + S0 + W[WordIdx - 7] + S1;
				}

				uint32 RegA = State[0];
				uint32 RegB = State[1];
				uint32 RegC = State[2];
				uint32 RegD = State[3];
				uint32 RegE = State[4];
				uint32 RegF = State[5];
				uint32 RegG = State[6];
				uint32 RegH = State[7];

				for (int32 RoundIdx = 0; RoundIdx < 64; ++RoundIdx)
				{
					const uint32 Sum1 = RotateRight32(RegE, 6u) ^ RotateRight32(RegE, 11u) ^ RotateRight32(RegE, 25u);
					const uint32 Ch = (RegE & RegF) ^ ((~RegE) & RegG);
					const uint32 Temp1 = RegH + Sum1 + Ch + RoundK[RoundIdx] + W[RoundIdx];
					const uint32 Sum0 = RotateRight32(RegA, 2u) ^ RotateRight32(RegA, 13u) ^ RotateRight32(RegA, 22u);
					const uint32 Maj = (RegA & RegB) ^ (RegA & RegC) ^ (RegB & RegC);
					const uint32 Temp2 = Sum0 + Maj;

					RegH = RegG;
					RegG = RegF;
					RegF = RegE;
					RegE = RegD + Temp1;
					RegD = RegC;
					RegC = RegB;
					RegB = RegA;
					RegA = Temp1 + Temp2;
				}

				State[0] += RegA;
				State[1] += RegB;
				State[2] += RegC;
				State[3] += RegD;
				State[4] += RegE;
				State[5] += RegF;
				State[6] += RegG;
				State[7] += RegH;
			}

			void Update(const uint8* Data, size_t Length)
			{
				if (!Data || Length == 0)
				{
					return;
				}
				TotalBytes += static_cast<uint64>(Length);
				size_t Offset = 0;

				if (BlockLen > 0)
				{
					const size_t Need = 64u - BlockLen;
					const size_t Take = (Length < Need) ? Length : Need;
					FMemory::Memcpy(Block + BlockLen, Data, Take);
					BlockLen += Take;
					Offset += Take;
					if (BlockLen == 64u)
					{
						TransformBlock(Block);
						BlockLen = 0;
					}
				}

				while (Offset + 64u <= Length)
				{
					TransformBlock(Data + Offset);
					Offset += 64u;
				}

				if (Offset < Length)
				{
					BlockLen = Length - Offset;
					FMemory::Memcpy(Block, Data + Offset, BlockLen);
				}
			}

			void Finalize(uint8 OutDigest[32])
			{
				const uint64 TotalBits = TotalBytes * 8ULL;

				Block[BlockLen++] = 0x80u;
				if (BlockLen > 56u)
				{
					if (BlockLen < 64u)
					{
						FMemory::Memzero(Block + BlockLen, 64u - BlockLen);
					}
					TransformBlock(Block);
					BlockLen = 0;
				}
				if (BlockLen < 56u)
				{
					FMemory::Memzero(Block + BlockLen, 56u - BlockLen);
				}

				for (int32 ByteIdx = 0; ByteIdx < 8; ++ByteIdx)
				{
					Block[56 + ByteIdx] = static_cast<uint8>((TotalBits >> (56 - ByteIdx * 8)) & 0xFFULL);
				}
				TransformBlock(Block);

				for (int32 WordIdx = 0; WordIdx < 8; ++WordIdx)
				{
					OutDigest[WordIdx * 4 + 0] = static_cast<uint8>((State[WordIdx] >> 24) & 0xFFu);
					OutDigest[WordIdx * 4 + 1] = static_cast<uint8>((State[WordIdx] >> 16) & 0xFFu);
					OutDigest[WordIdx * 4 + 2] = static_cast<uint8>((State[WordIdx] >> 8) & 0xFFu);
					OutDigest[WordIdx * 4 + 3] = static_cast<uint8>(State[WordIdx] & 0xFFu);
				}
			}
		};

		static inline void Sha256Raw(const uint8* Data, size_t Length, uint8 OutDigest[32])
		{
			FSha256Context Ctx;
			Ctx.Update(Data, Length);
			Ctx.Finalize(OutDigest);
		}

		static inline void HmacSha256Raw(const uint8* Key, size_t KeyLen, const uint8* Message, size_t MessageLen, uint8 OutMac[32])
		{
			uint8 KeyBlock[64];
			FMemory::Memzero(KeyBlock, sizeof(KeyBlock));

			if (Key && KeyLen > 0)
			{
				if (KeyLen > 64u)
				{
					Sha256Raw(Key, KeyLen, KeyBlock);
				}
				else
				{
					FMemory::Memcpy(KeyBlock, Key, KeyLen);
				}
			}

			uint8 InnerPad[64];
			uint8 OuterPad[64];
			for (int32 PadIdx = 0; PadIdx < 64; ++PadIdx)
			{
				InnerPad[PadIdx] = static_cast<uint8>(KeyBlock[PadIdx] ^ 0x36u);
				OuterPad[PadIdx] = static_cast<uint8>(KeyBlock[PadIdx] ^ 0x5cu);
			}

			uint8 InnerHash[32];
			{
				FSha256Context InnerCtx;
				InnerCtx.Update(InnerPad, 64u);
				InnerCtx.Update(Message, MessageLen);
				InnerCtx.Finalize(InnerHash);
			}
			{
				FSha256Context OuterCtx;
				OuterCtx.Update(OuterPad, 64u);
				OuterCtx.Update(InnerHash, 32u);
				OuterCtx.Finalize(OutMac);
			}

			FMemory::Memzero(KeyBlock, sizeof(KeyBlock));
			FMemory::Memzero(InnerPad, sizeof(InnerPad));
			FMemory::Memzero(OuterPad, sizeof(OuterPad));
			FMemory::Memzero(InnerHash, sizeof(InnerHash));
		}

		static inline FString BytesToLowerHex(const uint8* Bytes, int32 Length)
		{
			static constexpr TCHAR HexChars[17] = TEXT("0123456789abcdef");
			FString Out;
			Out.Reserve(Length * 2);
			for (int32 ByteIdx = 0; ByteIdx < Length; ++ByteIdx)
			{
				const uint8 B = Bytes[ByteIdx];
				Out.AppendChar(HexChars[(B >> 4) & 0x0Fu]);
				Out.AppendChar(HexChars[B & 0x0Fu]);
			}
			return Out;
		}
	} // namespace Detail

	/** Compute lowercase 64-character hex RFC-2104 HMAC-SHA256 over UTF-8 bytes of Secret and Message. */
	static inline FString HmacSha256Hex(const FString& Secret, const FString& Message)
	{
		const FTCHARToUTF8 KeyUtf8(*Secret);
		const FTCHARToUTF8 MsgUtf8(*Message);
		uint8 Digest[32];
		Detail::HmacSha256Raw(
			reinterpret_cast<const uint8*>(KeyUtf8.Get()),
			static_cast<size_t>(FMath::Max(0, KeyUtf8.Length())),
			reinterpret_cast<const uint8*>(MsgUtf8.Get()),
			static_cast<size_t>(FMath::Max(0, MsgUtf8.Length())),
			Digest);
		return Detail::BytesToLowerHex(Digest, 32);
	}

	/** Constant-time FString comparison to avoid timing side-channels when verifying HMAC digests. */
	static inline bool ConstantTimeEquals(const FString& A, const FString& B)
	{
		const int32 LenA = A.Len();
		const int32 LenB = B.Len();
		const int32 MaxLen = FMath::Max(LenA, LenB);
		uint32 Diff = static_cast<uint32>(LenA ^ LenB);
		for (int32 CharIdx = 0; CharIdx < MaxLen; ++CharIdx)
		{
			const uint32 Ca = (CharIdx < LenA) ? static_cast<uint32>(A[CharIdx]) : 0u;
			const uint32 Cb = (CharIdx < LenB) ? static_cast<uint32>(B[CharIdx]) : 0u;
			Diff |= (Ca ^ Cb);
		}
		return Diff == 0u;
	}

	/**
	 * Verify a signed Kachi Wars match token against canonical payload:
	 *   "<matchId>|<playerId>|<heroId>|<team>|<expUnixSec>"
	 * Token format: "<expUnixSec>.<64-char-lowercase-hmac-hex>"
	 * Rejects malformed tokens, expired tokens (expUnixSec + 30 < NowUnixSec), or mismatched HMACs.
	 */
	static inline bool VerifyMatchToken(
		const FString& Token,
		const FString& Secret,
		const FString& MatchId,
		const FString& PlayerId,
		const FString& HeroId,
		int32 Team,
		int64 NowUnixSec,
		FString& OutError)
	{
		OutError.Reset();

		if (Secret.IsEmpty())
		{
			OutError = TEXT("Server auth secret is empty");
			return false;
		}

		const FString CleanToken = Token.TrimStartAndEnd();
		if (CleanToken.IsEmpty())
		{
			OutError = TEXT("Missing match token");
			return false;
		}

		FString ExpPart;
		FString SigPart;
		if (!CleanToken.Split(TEXT("."), &ExpPart, &SigPart, ESearchCase::CaseSensitive, ESearchDir::FromStart))
		{
			OutError = TEXT("Malformed match token (missing delimiter)");
			return false;
		}

		if (ExpPart.IsEmpty() || ExpPart.Len() > 19)
		{
			OutError = TEXT("Malformed match token expiry");
			return false;
		}
		for (int32 Idx = 0; Idx < ExpPart.Len(); ++Idx)
		{
			const TCHAR Ch = ExpPart[Idx];
			if (Ch < TEXT('0') || Ch > TEXT('9'))
			{
				OutError = TEXT("Malformed match token expiry (non-digit)");
				return false;
			}
		}

		if (SigPart.Len() != 64)
		{
			OutError = TEXT("Malformed match token signature length");
			return false;
		}
		for (int32 Idx = 0; Idx < SigPart.Len(); ++Idx)
		{
			const TCHAR Ch = SigPart[Idx];
			const bool bIsLowerHex = (Ch >= TEXT('0') && Ch <= TEXT('9')) || (Ch >= TEXT('a') && Ch <= TEXT('f'));
			if (!bIsLowerHex)
			{
				OutError = TEXT("Malformed match token signature (expected 64 lowercase hex chars)");
				return false;
			}
		}

		const int64 ExpUnixSec = FCString::Atoi64(*ExpPart);
		if (ExpUnixSec <= 0)
		{
			OutError = TEXT("Invalid match token expiry timestamp");
			return false;
		}

		// Allow 30 seconds of clock skew grace
		if (ExpUnixSec + 30 < NowUnixSec)
		{
			OutError = TEXT("Match token expired");
			return false;
		}

		const FString CanonicalPayload = FString::Printf(
			TEXT("%s|%s|%s|%d|%s"),
			*MatchId,
			*PlayerId,
			*HeroId,
			Team,
			*LexToString(ExpUnixSec));

		const FString ExpectedSig = HmacSha256Hex(Secret, CanonicalPayload);
		if (!ConstantTimeEquals(SigPart, ExpectedSig))
		{
			OutError = TEXT("Invalid match token signature");
			return false;
		}

		return true;
	}
} // namespace KWHmacAuth
