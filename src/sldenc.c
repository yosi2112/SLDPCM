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

int main(int argc, char *argv[])
{
	SNDFILE *snd;
	SF_INFO sfinfo_rd;
	signed short *sigma;
	unsigned char *output;
	signed short *input;
	sf_count_t cnt;
	int ch;
	size_t frame_stride;
	size_t input_samples;
	size_t output_bytes;
	size_t encoded_idx;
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
		sigma = (signed short *)malloc(sizeof(signed short) * (size_t)sfinfo_rd.channels);

		if(input == NULL || output == NULL || sigma == NULL){
			fprintf(stderr, "Memory allocation failed.\n");
			free(input);
			free(output);
			free(sigma);
			sf_close(snd);
			exit(1);
		}

		if(sf_readf_short(snd, input, sfinfo_rd.frames) != sfinfo_rd.frames){
			fprintf(stderr, "Failed to read input samples.\n");
			free(input);
			free(output);
			free(sigma);
			sf_close(snd);
			exit(1);
		}
		memset(sigma, 0, sizeof(signed short) * (size_t)sfinfo_rd.channels);

		for(cnt = 0; cnt < sfinfo_rd.frames; cnt++){
			for(ch = 0; ch < sfinfo_rd.channels; ch += 2){
				unsigned char high_nibble;
				unsigned char low_nibble;
				signed short delta0;
				signed short delta1;
				signed short sample0;
				signed short sample1;
				signed short step0;
				signed short step1;

				sample0 = input[(size_t)cnt * (size_t)sfinfo_rd.channels + (size_t)ch];
				delta0 = (signed short)(sample0 - sigma[ch]);
				step0 = (signed short)tableconv(delta0);
				high_nibble = (unsigned char)tableconv2(delta0) & 0x0F;
				sigma[ch] = (signed short)chkrng((short)(sigma[ch] + step0));

				low_nibble = high_nibble;
				if(ch + 1 < sfinfo_rd.channels){
					sample1 = input[(size_t)cnt * (size_t)sfinfo_rd.channels + (size_t)(ch + 1)];
					delta1 = (signed short)(sample1 - sigma[ch + 1]);
					step1 = (signed short)tableconv(delta1);
					low_nibble = (unsigned char)tableconv2(delta1) & 0x0F;
					sigma[ch + 1] = (signed short)chkrng((short)(sigma[ch + 1] + step1));
				}

				encoded_idx = (size_t)cnt * frame_stride + (size_t)(ch / 2);
				output[encoded_idx] = (unsigned char)((high_nibble << 4) | low_nibble);
			}
		}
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
		free(sigma);
		sf_close(snd);
		exit(1);
	}

	fprintf(stdout, "Complete !\n");

	free(input);
	free(output);
	free(sigma);
	sf_close(snd);

	return 0;
}
