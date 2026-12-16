#ifndef CRYPTO_UTILS_H
#define CRYPTO_UTILS_H

#include <botan/auto_rng.h>
#include <botan/system_rng.h>
#include <botan/cipher_mode.h>
#include <botan/hash.h>
#include <botan/kdf.h>
#include <botan/pk_keys.h>
#include <botan/pubkey.h>   // PK_KEM_Encryptor / PK_KEM_Decryptor
#include <botan/ml_kem.h>   // ML-KEM key types (Botan 3)#include <botan/exceptn.h>
#include <botan/secmem.h>
#include <botan/x25519.h> // Changed from curve25519.h (Botan 2's X25519 header)
#include <botan/x509_key.h>
#include <cstdint>
#include <memory>
#include <span>      // std::span used below
#include <string>
#include <cstring>
#include <string_view>
#include <vector>

using BotanPrivKey = std::unique_ptr<Botan::Private_Key>;
using BotanPubKey = std::unique_ptr<Botan::Public_Key>;

inline constexpr std::string_view HANDSHAKE_LABEL = "p2p-file-transfer/session/v1";


struct MyKeys {
  BotanPrivKey x25519_priv;
  BotanPrivKey mlkem_priv;
};

struct PeerKeys {
  BotanPubKey x25519_pub;
  BotanPubKey mlkem_pub;
};

struct HybridKemResult {
  Botan::secure_vector<uint8_t> shared_key;          // concat(x25519_shared, mlkem_shared)
  std::vector<uint8_t>          encapsulated_x25519; // 32-byte ephemeral pub, sent to peer
  std::vector<uint8_t>          encapsulated_mlkem;  // ~1088-byte ML-KEM-768 ciphertext
};

struct HandshakeResp {
  std::vector<uint8_t> encapsulated_x25519;  // ~32 bytes (ephemeral pubkey)
  std::vector<uint8_t> encapsulated_mlkem;   // ~1088 bytes (ML-KEM-768 ciphertext)
  std::vector<uint8_t> salt;                 // 16–32 random bytes

  // Include this ONLY if you're doing mutual KEM (both sides encapsulate).
  // For one-direction KEM (responder-only), the initiator already has your
  // pub keys from nothing — it doesn't need them back.
  // std::vector<uint8_t> my_public_keys;
};
class P2PCrypto {


public:
  P2PCrypto();
  ~P2PCrypto();

  std::vector<uint8_t> serialize_my_public_keys() const; //hybrid pub blob
  static PeerKeys parse_peer_public_keys(std::span<const uint8_t> blob);

  HybridKemResult initiate_handshakes(const PeerKeys& peer);

  void respond_handshake(const HandshakeResp& msg);
  Botan::secure_vector<uint8_t> decapsulate_from(
    std::span<const uint8_t> encap_x25519,
    std::span<const uint8_t> encap_mlkem,
    std::span<const uint8_t> salt);



  // Returns the 32-byte public key
  std::vector<uint8_t> get_public_key() const;

  // Takes the peer's 32-byte public key and derives the symmetric session key
  void derive_shared_secret(const std::vector<uint8_t> &peer_pub);

  // Encrypts data in place (appends the MAC tag to the vector)
  // Nonce must be 12 bytes. For simplicity, we can increment a counter.
  void encrypt(std::vector<uint8_t> &data, uint64_t nonce_counter);

  // Decrypts data in place (verifies and removes the MAC tag)
  // Returns true if successful, false if MAC verification fails
  bool decrypt(std::vector<uint8_t> &data, uint64_t nonce_counter);

  // Static helper to hash a file
  static std::string hash_file(const std::string &filepath);

private:
  // Changed from X25519_PrivateKey
 // Botan::Curve25519_PrivateKey m_priv_key;
  BotanPrivKey x25519_priv;
  BotanPrivKey mlkem_priv;

  Botan::X25519_PrivateKey m_priv_key;
  Botan::secure_vector<uint8_t> m_session_key; // 32 bytes for ChaCha20
  std::unique_ptr<Botan::Cipher_Mode> m_enc;
  std::unique_ptr<Botan::Cipher_Mode> m_dec;

};

#endif
