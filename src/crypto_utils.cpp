#include "crypto_utils.h"
#include <botan/hex.h>
#include <fstream>
#include <iostream>
#include <span>
// P2PCrypto::P2PCrypto() : m_priv_key(Botan::system_rng()) {
//   m_enc = Botan::Cipher_Mode::create("ChaCha20Poly1305",
//                                      Botan::ENCRYPTION);
//   m_dec = Botan::Cipher_Mode::create("ChaCha20Poly1305",
//                                      Botan::DECRYPTION);
// }


P2PCrypto::P2PCrypto() : m_priv_key(Botan::system_rng()) {
  m_enc = Botan::Cipher_Mode::create("AES-256/GCM", Botan::Cipher_Dir::Encryption);
  m_dec = Botan::Cipher_Mode::create("AES-256/GCM", Botan::Cipher_Dir::Decryption);
}
P2PCrypto::~P2PCrypto() {}

std::vector<uint8_t> P2PCrypto::get_public_key() const {
  return m_priv_key.public_value();
}

void P2PCrypto::derive_shared_secret(const std::vector<uint8_t> &peer_pub) {
  Botan::PK_Key_Agreement ka(m_priv_key, Botan::system_rng(), "Raw");
  //PK_KEM_Encryptor takes only std::vector<uint8_t>& peer_pub so we need to split the peer's hybrid public key into x25519 and ml-kem part

  auto x25519_enc = Botan::PK_KEM_Encryptor(peer_x25519_pub, Botan::system_rng(), "HKDF(SHA-256)");
  auto mlkem_enc  = Botan::PK_KEM_Encryptor(peer_mlkem_pub,  Botan::system_rng(), "HKDF(SHA-256)");

  auto x_encaps = x25519_enc.encrypt(Botan::system_rng(), 32);
  auto m_encaps = mlkem_enc.encrypt(Botan::system_rng(), 32);


  auto shared_secret = ka.derive_key(0, peer_pub.data(), peer_pub.size()).bits_of();



  auto kem = Botan::KEM_Encryption::create("X25519+ML-KEM-768");
  auto enc = kem->encapsulate(m_priv_key.public_value());
  Botan::secure_vector<uint8_t> combined;
  combined += shared_secret;
  auto kdf = Botan::KDF::create("HKDF(SHA-256)");

  std::string salt_str = "p2p_file_transfer";
  std::vector<uint8_t> salt(salt_str.begin(), salt_str.end());

  m_session_key = kdf->derive_key(32, combined, salt, {});
  m_session_key.resize(32);

  m_enc->set_key(m_session_key);
  m_dec->set_key(m_session_key);
}

void P2PCrypto::encrypt(std::vector<uint8_t> &data, uint64_t nonce_counter) {
  std::vector<uint8_t> nonce(12, 0);
  for (int i = 0; i < 8; ++i) {
    nonce[i] = (nonce_counter >> (8 * i)) & 0xFF;
  }

  // Botan 2 requires pointer and length
  m_enc->start(nonce.data(), nonce.size());
  
  // Botan 2 strictly requires secure_vector for cipher finish()
  Botan::secure_vector<uint8_t> sec_data(data.begin(), data.end());
  m_enc->finish(sec_data);
  
  // Copy back to standard vector
  data.assign(sec_data.begin(), sec_data.end());
}

bool P2PCrypto::decrypt(std::vector<uint8_t> &data, uint64_t nonce_counter) {
  std::vector<uint8_t> nonce(12, 0);
  for (int i = 0; i < 8; ++i) {
    nonce[i] = (nonce_counter >> (8 * i)) & 0xFF;
  }

  m_dec->start(nonce.data(), nonce.size());
  Botan::secure_vector<uint8_t> ct(data.begin(), data.end());
  
  try {
    m_dec->finish(ct);
    data.assign(ct.begin(), ct.end());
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
  // Botan 2 hex_encode expects pointer and length
  return Botan::hex_encode(digest.data(), digest.size());
}
