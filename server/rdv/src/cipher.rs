//! Checksum, encryption and compression of a packet. The RC4 key is a constant of the library (`RC4Encryption`'s
//! constructor) and starts afresh for every packet: it hides nothing from anybody. Treat the traffic as readable.

const KEY: &[u8] = b"CD&ML";

/// `Buffer::ComputeCheckSum`: the 32-bit words and what is left over, added to `seed`.
pub fn checksum(data: &[u8], seed: u32) -> u32 {
    data.chunks(4).fold(seed, |sum, chunk| {
        let mut word = [0; 4];
        word[..chunk.len()].copy_from_slice(chunk);
        sum.wrapping_add(u32::from_le_bytes(word))
    })
}

/// `StreamSettings::SetKey`: the checksum's seed for an access key, the word both sides must share.
pub fn seed(access_key: &str) -> u32 {
    checksum(access_key.as_bytes(), 0)
}

/// `RC4Encryption::EncryptDecrypt`, which is its own inverse.
pub fn rc4(data: &mut [u8]) {
    let mut s: [u8; 256] = std::array::from_fn(|i| i as u8);
    let mut j = 0u8;
    for i in 0..256 {
        j = j.wrapping_add(s[i]).wrapping_add(KEY[i % KEY.len()]);
        s.swap(i, j as usize);
    }
    let (mut i, mut j) = (0u8, 0u8);
    for b in data {
        i = i.wrapping_add(1);
        j = j.wrapping_add(s[i as usize]);
        s.swap(i as usize, j as usize);
        *b ^= s[s[i as usize].wrapping_add(s[j as usize]) as usize];
    }
}

/// `ZLibCompression::CompressImpl`'s stored form, a zero and the data, which the client also accepts.
pub fn store(data: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(data.len() + 1);
    out.push(0);
    out.extend_from_slice(data);
    out
}

/// `ZLibCompression::DecompressImpl`. `None` if it isn't valid or grows past `limit`.
pub fn expand(data: &[u8], limit: usize) -> Option<Vec<u8>> {
    match data.split_first()? {
        (0, rest) => (rest.len() <= limit).then(|| rest.to_vec()),
        (_, rest) => miniz_oxide::inflate::decompress_to_vec_zlib_with_limit(rest, limit).ok(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn checksum_of_a_connection_request() {
        // sent by the original client with the access key "test"
        let packet = [0x3f, 0x31, 0x20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        assert_eq!(checksum(&packet, seed("test")), 0x7493_96b3);
    }

    #[test]
    fn rc4_twice_is_nothing() {
        let mut data = b"some data".to_vec();
        rc4(&mut data);
        assert_ne!(data, b"some data");
        rc4(&mut data);
        assert_eq!(data, b"some data");
    }

    #[test]
    fn expansion_is_limited() {
        let mut bomb = vec![255];
        bomb.extend(miniz_oxide::deflate::compress_to_vec_zlib(&vec![0; 1 << 20], 9));
        assert!(expand(&bomb, 1 << 16).is_none());
        assert_eq!(expand(&bomb, 1 << 20).unwrap().len(), 1 << 20);
        assert_eq!(expand(&store(b"abc"), 3).unwrap(), b"abc");
        assert!(expand(&[], 10).is_none());
        assert!(expand(&[1, 2, 3], 10).is_none());
    }
}
