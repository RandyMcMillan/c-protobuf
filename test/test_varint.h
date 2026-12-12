#include "varint.h"

int test_varint() {

	unsigned long long ull = 150;
	size_t buffer_size = 256;
	unsigned char buffer[buffer_size];

	memset(buffer, 0, 256);

	size_t results;
	varint_encode(ull, buffer, buffer_size, &results);

	unsigned int pos0 = (unsigned int)buffer[0];
	unsigned int pos1 = (unsigned int)buffer[1];

	if ( pos0 != 150) {
		printf("Expected %d but got %d at position 0\n", 150, pos0);
		return 0;
	}

	if (pos1 != 1) {
		printf("Expected %d but got %d at position 1\n", 2, pos1);
		return 0;
	}

	// now do the reverse

	unsigned long long newVal = varint_decode(buffer, (int)results, &results);

	if (newVal != ull) {
		printf("Expected %llu but received %llu\n", ull, newVal);
		return 0;
	}

	return 1;
}

/* Exact wire vectors across every varint length boundary. Guards against
 * signed/unsigned char truncation of the continuation mask on arm64 Linux. */
int test_varint_unsigned_char_boundaries(void) {
	static const struct {
		unsigned long long value;
		size_t len;
		unsigned char wire[10];
	} vectors[] = {
		{0ULL, 1, {0x00}},
		{127ULL, 1, {0x7f}},
		{128ULL, 2, {0x80, 0x01}},
		{255ULL, 2, {0xff, 0x01}},
		{256ULL, 2, {0x80, 0x02}},
		{302ULL, 2, {0xae, 0x02}},
		{16383ULL, 2, {0xff, 0x7f}},
		{16384ULL, 3, {0x80, 0x80, 0x01}},
		{16511ULL, 3, {0xff, 0x80, 0x01}},
		{300000000000ULL, 6, {0x80, 0xf0, 0x92, 0xcb, 0xdd, 0x08}},
		{9223372036854775808ULL, 10, {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01}},
		{18446744073709551615ULL, 10, {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x01}},
	};
	for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); i++) {
		unsigned char buf[16];
		size_t written = 0;
		memset(buf, 0, sizeof(buf));
		if (varint_encoding_length(vectors[i].value) != (int)vectors[i].len) {
			printf("length mismatch for %llu: got %d expected %zu\n",
			       vectors[i].value, varint_encoding_length(vectors[i].value), vectors[i].len);
			return 0;
		}
		varint_encode(vectors[i].value, buf, (int)sizeof(buf), &written);
		if (written != vectors[i].len || memcmp(buf, vectors[i].wire, vectors[i].len) != 0) {
			printf("wire mismatch for %llu: wrote %zu bytes, first=%02x expected %zu bytes, first=%02x\n",
			       vectors[i].value, written, buf[0], vectors[i].len, vectors[i].wire[0]);
			return 0;
		}
		size_t consumed = 0;
		unsigned long long decoded = varint_decode(buf, (int)written, &consumed);
		if (consumed != written || decoded != vectors[i].value) {
			printf("roundtrip mismatch for %llu: got %llu (%zu bytes)\n",
			       vectors[i].value, decoded, consumed);
			return 0;
		}
	}
	return 1;
}
