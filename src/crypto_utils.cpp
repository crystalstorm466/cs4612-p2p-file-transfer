#include "crypto_utils.h"
#include <botan/hex.h>
#include <fstream>
#include <iostream>

P2PCrypto::P2PCrypto() : m_priv_key(Botan::system_rng()) {
  m_enc = Botan::Cipher_Mode::create("ChaCha20Poly1305",
                                     Botan::Cipher_Dir::Encryption);
  m_dec = Botan::Cipher_Mode::create("ChaCha20Poly1305",
                                     Botan::Cipher_Dir::Decryption);
}

P2PCrypto::~P2PCrypto() {}

std::vector<uint8_t> P2PCrypto::get_public_key() const {
  return m_priv_key.public_value();
}

void P2PCrypto::derive_shared_secret(const std::vector<uint8_t> &peer_pub) {
  Botan::PK_Key_Agreement ka(m_priv_key, Botan::system_rng(), "Raw");
  auto shared_secret = ka.derive_key(0, peer_pub).bits_of();

  auto kdf = Botan::KDF::create("HKDF(SHA-256)");
  std::string salt_str = "p2p_file_transfer";
  std::vector<uint8_t> salt(salt_str.begin(), salt_str.end());
  std::vector<uint8_t> label;

  m_session_key.resize(32);
  kdf->derive_key(m_session_key, shared_secret, salt, label);

  m_enc->set_key(m_session_key);
  m_dec->set_key(m_session_key);
}

void P2PCrypto::encrypt(std::vector<uint8_t> &data, uint64_t nonce_counter) {
  std::vector<uint8_t> nonce(12, 0);
  // write counter to nonce
  for (int i = 0; i < 8; ++i) {
    nonce[i] = (nonce_counter >> (8 * i)) & 0xFF;
  }

  m_enc->start(nonce);
  m_enc->finish(data);
}

bool P2PCrypto::decrypt(std::vector<uint8_t> &data, uint64_t nonce_counter) {
  std::vector<uint8_t> nonce(12, 0);
  for (int i = 0; i < 8; ++i) {
    nonce[i] = (nonce_counter >> (8 * i)) & 0xFF;
  }

  m_dec->start(nonce);
  try {
    m_dec->finish(data);
    return true;
  } catch (const Botan::Exception &e) {
    std::cerr << "Decryption/MAC verification failed: " << e.what() << "\n";
    return false;
  }
}

std::string P2PCrypto::hash_file(const std::string &filepath) {
  auto hash = Botan::HashFunction::create("SHA-256");
  std::ifstream fs(filepath, std::ios::binary);
  if (!fs)
    return "";

  std::vector<uint8_t> buffer(4096);
  while (fs.good()) {
    fs.read(reinterpret_cast<char *>(buffer.data()), buffer.size());
    hash->update(buffer.data(), fs.gcount());
  }

  auto digest = hash->final();
  return Botan::hex_encode(digest);
}
