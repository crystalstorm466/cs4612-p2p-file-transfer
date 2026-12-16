#include "crypto_utils.h"
#include <botan/hex.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <span>
#include <botan/x25519.h>

// P2PCrypto::P2PCrypto() : m_priv_key(Botan::system_rng()) {
//   m_enc = Botan::Cipher_Mode::create("ChaCha20Poly1305",
//                                      Botan::ENCRYPTION);
//   m_dec = Botan::Cipher_Mode::create("ChaCha20Poly1305",
//                                      Botan::DECRYPTION);
// }



//Botan 3
/*
 * Public key / private key are abstract -> unique ptr
 * Secret Botan::secure_vector<uint8_t>
 * Public/wire bytes -> std::vector<uint8_t>
 *
*/




P2PCrypto::P2PCrypto() : m_priv_key(Botan::system_rng()) {
  x25519_priv = std::make_unique<Botan::X25519_PrivateKey>(Botan::system_rng());
  mlkem_priv = std::make_unique<Botan::ML_KEM_PrivateKey>(
    Botan::system_rng(), Botan::ML_KEM_Mode::ML_KEM_768);


  m_enc = Botan::Cipher_Mode::create("AES-256/GCM", Botan::Cipher_Dir::Encryption);
  m_dec = Botan::Cipher_Mode::create("AES-256/GCM", Botan::Cipher_Dir::Decryption);
}
P2PCrypto::~P2PCrypto() {}

std::vector<uint8_t> P2PCrypto::get_public_key() const {
  return m_priv_key.public_value();
}

PeerKeys P2PCrypto::parse_peer_public_keys(std::span<const uint8_t> blob) {
  size_t off = 0;

  auto read_blob = [&]() -> std::vector<uint8_t> {
    uint32_t n = 0;
    if (off + sizeof(n) > blob.size())
      throw Botan::Decoding_Error("parse_peer_public_keys: truncated len");
    std::memcpy(&n, blob.data() + off ,sizeof(n));
    off += sizeof(n);
    if (off + n > blob.size())
      throw Botan::Decoding_Error("parse_peer_public_keys: truncated payload");

    std::vector<uint8_t> v(blob.begin() + off, blob.begin() + off + n);
    off += n;
    return v;
  };

  auto x_bytes = read_blob();
  auto m_bytes = read_blob();
  PeerKeys k;

  k.x25519_pub = Botan::X509::load_key(x_bytes);
  k.mlkem_pub = Botan::X509::load_key(m_bytes);

  return k;
}

std::vector<uint8_t> P2PCrypto::serialize_my_public_keys() const {


  std::vector<uint8_t> out;
  auto put = [&](const Botan::Public_Key& key) {
    auto der = Botan::X509::BER_encode(key);
    uint32_t n = static_cast<uint32_t>(der.size());
    out.insert(out.end(), reinterpret_cast<const uint8_t*>(&n),
                          reinterpret_cast<const uint8_t*>(&n) + 4);
    out.insert(out.end(), der.begin(), der.end());
  };

  put(*x25519_priv->public_key());
  put(*mlkem_priv->public_key());
  return out;
}


HybridKemResult P2PCrypto::initiate_handshakes(const PeerKeys& peerk)  {

  Botan::PK_Key_Agreement x_ka(*x25519_priv, Botan::system_rng(), "Raw");
  const auto peer_x25519_bytes = peerk.x25519_pub->raw_public_key_bits();

  auto x_shared = x_ka.derive_key(
    32,
    std::span<const uint8_t>(peer_x25519_bytes.data(),
                             peer_x25519_bytes.size())
  ).bits_of();


  // auto x_kem = Botan::PK_KEM_Encryptor(*peerk.x25519_pub, Botan::system_rng(), "HKDF(SHA-256)").encrypt(Botan::system_rng(), 32);
  // auto m_kem = Botan::PK_KEM_Encryptor(*peerk.mlkem_pub, Botan::system_rng(), "HKDF(SHA-256)").encrypt(Botan::system_rng(), 32);
  std::string salt_str = "p2p_file_transfer";
  std::vector<uint8_t> salt(salt_str.begin(), salt_str.end());

  auto kem_options = Botan::PK_KEM_Options().with_kdf("HKDF(SHA-256)");
  Botan::PK_KEM_Encryptor mlkem_enc(*peerk.mlkem_pub, kem_options);
  auto m_kem = mlkem_enc.encrypt(Botan::system_rng(), 32, salt);
  Botan::secure_vector<uint8_t> combined;
  combined += x_shared;
  combined += m_kem.shared_key();



  auto m_shared = m_kem.shared_key();
  auto m_encapsulated = m_kem.encapsulated_shared_key();

  auto kdf = Botan::KDF::create("HKDF(SHA-256)");
  m_session_key = kdf->derive_key(32,
                                  std::span<const uint8_t>(combined.data(), combined.size()),
                                  std::span<const uint8_t>(salt),
                                  std::span<const uint8_t>(
                                    reinterpret_cast<const uint8_t*>(HANDSHAKE_LABEL.data()),
                                                           HANDSHAKE_LABEL.size()));
  m_enc->set_key(m_session_key);
  m_dec->set_key(m_session_key);
  HybridKemResult r;
  r.shared_key = std::move(combined);
  r.encapsulated_x25519 = x25519_priv->public_key()->raw_public_key_bits();

  r.encapsulated_mlkem = m_kem.encapsulated_shared_key();

  return r;
}

void P2PCrypto::respond_handshake(const HandshakeResp& msg) {
  //decapsulate w/ own private keys basically opposite of what we just did in initiate_handshakes()
  Botan::PK_Key_Agreement x_ka(*x25519_priv, Botan::system_rng(), "Raw");
  auto x_shared = x_ka.derive_key(32,
                                  std::span<const uint8_t> (msg.encapsulated_x25519.data(),
                                  msg.encapsulated_x25519.size())
                       ).bits_of();

  auto kem_options = Botan::PK_KEM_Options().with_kdf("HKDF(SHA-256)");
  Botan::PK_KEM_Decryptor mlkem_dec(*mlkem_priv, Botan::system_rng(), kem_options);



  //auto x_shared = xkem_dec.decrypt(msg.encapsulated_x25519, 32, msg.salt);
  auto m_shared = mlkem_dec.decrypt(msg.encapsulated_mlkem,  32, msg.salt);

  Botan::secure_vector<uint8_t> combined;
  combined += x_shared;
  combined += m_shared;

  auto kdf = Botan::KDF::create("HKDF(SHA-256)");

  m_session_key = kdf->derive_key(32,
                                  std::span<const uint8_t>(combined.data(), combined.size()),
                                  std::span<const uint8_t>(msg.salt),
                                  std::span<const uint8_t>(
                                    reinterpret_cast<const uint8_t*>(HANDSHAKE_LABEL.data()),
                                                           HANDSHAKE_LABEL.size()));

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
