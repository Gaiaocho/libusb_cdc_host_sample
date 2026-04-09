#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <errno.h> 


// include libusb
#include <libusb-1.0/libusb.h>

#define VENDOR_ID  0x1209
#define PRODUCT_ID 0x0001


#define ACM_CTRL_DTR 0x01
#define ACM_CTRL_RTS 0x02


//global variable for device handle 


static struct libusb_device_handle *devh = NULL; 


// endpoint addresses 
static int ep_in_addr = 0x82; 
static int ep_out_addr = 0x01;


// define write to device by writing to ep_out
void write_buf()
{
	int actual_length = 0; 
	clock_t begin, end;
	
	// Read in the binary
	FILE *fp = fopen("6meg.bin", "rb");
	// check is is valid
	if(fp == NULL) {
		printf("File not found! \n");  
	}
	// find size in bytes
	fseek(fp, 0L, SEEK_END); 
	long int file_size = ftell(fp);
	fseek(fp, 0L, SEEK_SET);
	printf("File found with %ld bytes\n", file_size);
	struct timespec now, tmstart;
	clock_gettime(CLOCK_REALTIME, &tmstart);

	uint8_t buffer[512000] = {0};
	int byte = 0;

	int total_read = 0;

	while(1) {

		byte = fread(buffer, 1, sizeof(buffer), fp);

		if(byte == -1) {
			printf("Encountered an error (%d)", byte);
			break;
		} else if (byte == 0) {
			printf("File ended");
			break;
		} 
		
		int ret = libusb_bulk_transfer(devh, ep_out_addr, buffer, byte, 
					&actual_length, 0); 
		if(ret < 0) 
		{
			fprintf(stderr, "Error while sending char (%d) \n", ret); 
		}
		
		total_read += byte;
	}

	clock_gettime(CLOCK_REALTIME, &now);




	double seconds = (double)((now.tv_sec+now.tv_nsec*1e-9) 
			- (double)(tmstart.tv_sec+tmstart.tv_nsec*1e-9));
	printf("Transferred (%d) bytes transferred out in (%f) seconds \n At %f kb/s \n", 
			total_read, seconds, (file_size/seconds)/1024);
}


//define read from device by collecting from ep_in
int read_chars(unsigned char * data, int size) {
	int actual_length;
	int rc = libusb_bulk_transfer(devh, ep_in_addr, data, size, &actual_length, 1000); 

	if(rc == LIBUSB_ERROR_TIMEOUT) {
		printf("timeout (%d)\n", actual_length);
		return -1;
	}else if( rc < 0) {
		fprintf(stderr, "Error while waiting for char \n");
		return -1;
	}

	return actual_length; 
}


int main(int argc, char **argv) {
	int rc; 

	//initialize libusb 
	rc = libusb_init(NULL);
	if(rc < 0) {
		fprintf(stderr, "Error initializing libusb :%s\n", libusb_error_name(rc));
		exit(1);
	}
	printf("libusb initialized \n");

	//set max debugging 
	libusb_set_debug(NULL, 3);
	printf("libusd log level set to INFO \n");

	//find the device
	devh = libusb_open_device_with_vid_pid(NULL, VENDOR_ID, PRODUCT_ID); 

	if(!devh) {
		fprintf(stderr, "Error finding USB device\n"); 
		goto out; 
	} else {
		printf("Found device %02x  %02x \n", VENDOR_ID, PRODUCT_ID);
	}

	/*
	 * Since devices are plug and play they are enumerated 
	 * and attached to the kernel driver as soon as they are plugged in 
	 * so in order to take over this we have to disconnect the interaces
	 */
	for (int if_num = 0; if_num < 2; if_num++) {
		if(libusb_kernel_driver_active(devh, if_num)) {
			libusb_detach_kernel_driver(devh, if_num); 
		}

		rc = libusb_claim_interface(devh, if_num); 
		if(rc < 0) {
			fprintf(stderr, "Error claiming interace: %s\n", 
					libusb_error_name(rc));
			goto out; 
		}
	}

	printf("Device : %02x has been claimed \n", PRODUCT_ID);


	rc = libusb_control_transfer(devh, 0x21, 0x22, ACM_CTRL_DTR | ACM_CTRL_RTS, 0, NULL, 0, 0);

	if(rc < 0) {
		fprintf(stderr, "Error during control transfer 1: %s\n", 
				libusb_error_name(rc)); 
	}

	unsigned char encoding[] =  {0x80, 0x25, 0x00, 0x00, 0x00, 0x00, 0x08}; 
	rc = libusb_control_transfer(devh, 0x21, 0x20, 0, 0, encoding, 
			sizeof(encoding), 0); 

	if(rc < 0) {
		fprintf(stderr, "Error during control transfer : %s \n",
				libusb_error_name(rc));
	}

	printf("LINE CODING set! \n");

	unsigned char buf[65]; 
	int len; 

	write_buf();

	libusb_release_interface(devh, 0); 

out:
	if(devh)
		libusb_close(devh); 
	libusb_exit(NULL);
	return rc; 
}

