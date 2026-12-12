#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>
#include <sndfile.h>

int Write_Sld(char *filename, unsigned char *data, unsigned char ch, unsigned long rate, unsigned long datasize)
{
	FILE *fp;
	unsigned char header_buf[0x10];
	uint32_t datasize32;
	unsigned short vers;

	if((fp = fopen(filename, "wb")) == NULL){
		fprintf(stderr, "Error: %s could not open.", filename);
		return 1;
	}

	if(datasize > 0xFFFFFFFFUL){
		fprintf(stderr, "Error: data size is too large.\n");
		fclose(fp);
		return 1;
	}

	vers = 130;
	datasize32 = (uint32_t)datasize;

	header_buf[0] = 'S';
	header_buf[1] = 'L';
	header_buf[2] = 'D';
	memcpy(header_buf + 3, &vers, sizeof(vers));
	memcpy(header_buf + 5, &rate, 2);
	memcpy(header_buf + 8, &ch, 1);
	memcpy(header_buf + 9, &datasize32, sizeof(datasize32));
	header_buf[13] = 0;
	header_buf[14] = 0;
	header_buf[15] = 0;

	fwrite(header_buf, sizeof(unsigned char), 0x10, fp);
	fwrite(data, sizeof(unsigned char), datasize, fp);

	fclose(fp);
	return 0;
}

int chkrng(short n)
{
	if (n <= -32768)
	{
		return -32768;
	}
	else if (n >= 32767)
	{
		return 32767;
	}
	else
	{
		return n;
	}
}

int tableconv2(short n)
{
	if(n >= 16384){
		return 15;
	}
	else if( n >= 8192)
	{
		return 14;
	}
	else if( n >= 4096)
	{
		return 13;
	}
	else if( n >= 2048)
	{
		return 12;
	}
	else if( n >= 1024)
	{
		return 11;
	}
	else if( n >=  512)
	{
		return 10;
	}
	else if( n >=  256)
	{
		return 9;
	}
	else if( n >= -255)
	{
		return 8;
	}
	else if( n >= -511)
	{
		return 7;
	}
	else if( n >= -1023)
	{
		return 6;
	}
	else if( n >= -2047)
	{
		return 5;
	}
	else if( n >= -4095)
	{
		return 4;
	}
	else if( n >= -8191)
	{
		return 3;
	}
	else if( n >= -16383)
	{
		return 2;
	}
	else if( n >= -32767)
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int tableconv(short n)
{
	if(n >= 16384){
		return 16384;
	}
	else if( n >= 8192)
	{
		return 8192;
	}
	else if( n >= 4096)
	{
		return 4096;
	}
	else if( n >= 2048)
	{
		return 2048;
	}
	else if( n >= 1024)
	{
		return 1024;
	}
	else if( n >=  512)
	{
		return 512;
	}
	else if( n >=  256)
	{
		return 256;
	}
	else if( n >= -255)
	{
		return 0;
	}
	else if( n >= -511)
	{
		return -256;
	}
	else if( n >= -1023)
	{
		return -512;
	}
	else if( n >= -2047)
	{
		return -1024;
	}
	else if( n >= -4095)
	{
		return -2048;
	}
	else if( n >= -8191)
	{
		return -4096;
	}
	else if( n >= -16383)
	{
		return -8192;
	}
	else if( n >= -32767)
	{
		return -16384;
	}
	else
	{
		return -32768;
	}
}


/* ---- fast encoder ----
 * tableconv()/tableconv2() each walk up to 15 comparisons per sample, and
 * both classify the same delta.  Precompute their combined result for all
 * 65536 possible delta values once at startup; encoding a sample then
 * costs one table lookup.
 *
 * sigma is kept as uint16_t bit patterns: the original code computed
 * delta = (short)(sample - sigma) and sigma = (short)(sigma + step),
 * i.e. arithmetic modulo 65536 (chkrng() is the identity on short input,
 * so it never actually clamps).  Unsigned arithmetic reproduces that
 * wrap-around exactly, with defined behaviour.  Output is bit-identical.
 */
typedef struct {
	signed short step;
	unsigned char code;
	unsigned char reserved;
} SldEntry;

static SldEntry sld_table[65536];

static void build_sld_table(void)
{
	int i;
	for(i = 0; i < 65536; i++){
		int delta = (i < 32768) ? i : i - 65536;
		sld_table[i].step = (signed short)tableconv((short)delta);
		sld_table[i].code = (unsigned char)tableconv2((short)delta);
		sld_table[i].reserved = 0;
	}
}

static void encode_samples(const signed short *restrict input,
			   unsigned char *restrict output,
			   sf_count_t frames, int channels)
{
	sf_count_t cnt;
	const signed short *p = input;
	unsigned char *o = output;

	if(channels == 2){
		uint16_t sigma0 = 0, sigma1 = 0;
		for(cnt = 0; cnt < frames; cnt++){
			const SldEntry *e0 = &sld_table[(uint16_t)((uint16_t)p[0] - sigma0)];
			const SldEntry *e1 = &sld_table[(uint16_t)((uint16_t)p[1] - sigma1)];
			sigma0 = (uint16_t)(sigma0 + (uint16_t)e0->step);
			sigma1 = (uint16_t)(sigma1 + (uint16_t)e1->step);
			*o++ = (unsigned char)((e0->code << 4) | e1->code);
			p += 2;
		}
		return;
	}

	if(channels == 1){
		uint16_t sigma0 = 0;
		for(cnt = 0; cnt < frames; cnt++){
			const SldEntry *e0 = &sld_table[(uint16_t)((uint16_t)p[0] - sigma0)];
			sigma0 = (uint16_t)(sigma0 + (uint16_t)e0->step);
			*o++ = (unsigned char)((e0->code << 4) | e0->code);
			p += 1;
		}
		return;
	}

	{
		uint16_t sigma[7] = {0, 0, 0, 0, 0, 0, 0};
		int ch;
		for(cnt = 0; cnt < frames; cnt++){
			for(ch = 0; ch < channels; ch += 2){
				const SldEntry *e0 = &sld_table[(uint16_t)((uint16_t)p[ch] - sigma[ch])];
				unsigned char high_nibble = e0->code;
				unsigned char low_nibble = high_nibble;
				sigma[ch] = (uint16_t)(sigma[ch] + (uint16_t)e0->step);
				if(ch + 1 < channels){
					const SldEntry *e1 = &sld_table[(uint16_t)((uint16_t)p[ch + 1] - sigma[ch + 1])];
					low_nibble = e1->code;
					sigma[ch + 1] = (uint16_t)(sigma[ch + 1] + (uint16_t)e1->step);
				}
				*o++ = (unsigned char)((high_nibble << 4) | low_nibble);
			}
			p += channels;
		}
	}
}

int main(int argc, char *argv[])
{
	SNDFILE *snd;
	SF_INFO sfinfo_rd;
	unsigned char *output;
	signed short *input;
	size_t frame_stride;
	size_t input_samples;
	size_t output_bytes;
	uint32_t output_bytes32;

	if(argc != 3){
		fprintf(stdout, "\nSLDPCM COMMANDLINE ENCODER VER. 2.1\n\n");
		fprintf(stdout, "\tOriginal code by Siska Technology Research Laboratory\n");
		fprintf(stdout, "\tReprogram by yosi (Y.C.S.)\n\n");
		fprintf(stdout, "\tSpecial thanks:\n\t\tTwitter, Inc.\n\t\tniwango, inc.\n\t\tIRC@2ch 'omoneta' Channel members\n\n");
		fprintf(stdout, "Usage: SLDENC <inputfile> <outputfile>\n");
		exit(1);
	}

	memset(&sfinfo_rd, 0, sizeof(sfinfo_rd));

	fprintf(stdout, "\nSLDPCM COMMANDLINE ENCODER VER. 2.1\n\n");
	fprintf(stdout, "\tOriginal code by Siska Technology Research Laboratory\n");
	fprintf(stdout, "\tReprogram by yosi (Y.C.S.)\n\n");
	fprintf(stdout, "\tSpecial thanks:\n\t\tTwitter, Inc.\n\t\tniwango, inc.\n\t\tIRC@2ch 'omoneta' Channel members\n\n");

	fprintf(stderr, "Reading...\n");
	if((snd = sf_open(argv[1], SFM_READ, &sfinfo_rd)) == NULL){
		exit(1);
	}

	if(sfinfo_rd.channels < 1 || sfinfo_rd.channels > 7){
		fprintf(stderr, "Unsupported channel count: %d (supported: 1 to 7)\n", sfinfo_rd.channels);
		sf_close(snd);
		exit(1);
	}

	fprintf(stderr, "Encoding...\n");

	if((sfinfo_rd.format) == 0x010002){
		if(sfinfo_rd.frames < 0){
			fprintf(stderr, "Invalid frame count.\n");
			sf_close(snd);
			exit(1);
		}

		frame_stride = (size_t)((sfinfo_rd.channels + 1) / 2);
		input_samples = (size_t)sfinfo_rd.frames * (size_t)sfinfo_rd.channels;
		output_bytes = (size_t)sfinfo_rd.frames * frame_stride;
		if((size_t)sfinfo_rd.frames != 0){
			if(input_samples / (size_t)sfinfo_rd.frames != (size_t)sfinfo_rd.channels){
				fprintf(stderr, "Input size overflow.\n");
				sf_close(snd);
				exit(1);
			}
			if(output_bytes / (size_t)sfinfo_rd.frames != frame_stride){
				fprintf(stderr, "Output size overflow.\n");
				sf_close(snd);
				exit(1);
			}
		}
		if(output_bytes > 0xFFFFFFFFUL){
			fprintf(stderr, "Encoded data is too large.\n");
			sf_close(snd);
			exit(1);
		}
		output_bytes32 = (uint32_t)output_bytes;

		input = (signed short *)malloc(sizeof(signed short) * input_samples);
		output = (unsigned char *)malloc(sizeof(unsigned char) * output_bytes);

		if(input == NULL || output == NULL){
			fprintf(stderr, "Memory allocation failed.\n");
			free(input);
			free(output);
			sf_close(snd);
			exit(1);
		}

		if(sf_readf_short(snd, input, sfinfo_rd.frames) != sfinfo_rd.frames){
			fprintf(stderr, "Failed to read input samples.\n");
			free(input);
			free(output);
			sf_close(snd);
			exit(1);
		}
		build_sld_table();
		encode_samples(input, output, sfinfo_rd.frames, sfinfo_rd.channels);
	}
	else{
		fprintf(stderr, "Non 16-bit un-compressed wave !\n");
		sf_close(snd);
		exit(1);
	}

	if(Write_Sld(argv[2], output, sfinfo_rd.channels, sfinfo_rd.samplerate, output_bytes32) != 0)
	{
		free(input);
		free(output);
			sf_close(snd);
		exit(1);
	}

	fprintf(stdout, "Complete !\n");

	free(input);
	free(output);
	sf_close(snd);

	return 0;
}
