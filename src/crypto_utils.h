#ifndef CRYPTO_UTILS_H
#define CRYPTO_UTILS_H

#include <botan/auto_rng.h>
#include <botan/system_rng.h>
#include <botan/cipher_mode.h>
#include <botan/hash.h>
#include <botan/kdf.h>
#include <botan/pubkey.h>
#include <botan/pk_keys.h>
#include <botan/pk_kem.h>
#include <botan/exceptn.h>
#include <botan/secmem.h>
#include <botan/x25519.h> // Changed from x25519.h
#include <botan/x509_key.h>
#include <cstdint>
#include <memory>
#include <string>
#include <cstring>
#include <vector>

class P2PCrypto {
public:
  P2PCrypto();
  ~P2PCrypto();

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
  Botan::X25519_PrivateKey m_priv_key;
  Botan::secure_vector<uint8_t> m_session_key; // 32 bytes for ChaCha20
  std::unique_ptr<Botan::Cipher_Mode> m_enc;
  std::unique_ptr<Botan::Cipher_Mode> m_dec;
};

#endif
