#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h> 


// include libusb
#include <libusb-1.0/libusb.h>

#define VENDOR_ID  0x2fe3
#define PRODUCT_ID 0x0001


#define ACM_CTRL_DTR 0x01
#define ACM_CTRL_RTS 0x02


//global variable for device handle 


static struct libusb_device_handle *devh = NULL; 


// endpoint addresses 
static int ep_in_addr = 0x82; 
static int ep_out_addr = 0x01;


// define write to device
void write_char(unsigned char c)
{
	int actual_length; 
	int ret = libusb_bulk_transfer(devh, ep_out_addr, &c, 1, &actual_length, 0); 
	if(ret < 0) 
	{
		fprintf(stderr, "Error while sending char (%d) \n", ret); 
	}
}


//define read from device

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

	//set max debugging 
	libusb_set_debug(NULL, 3); 

	//find the device
	devh = libusb_open_device_with_vid_pid(NULL, VENDOR_ID, PRODUCT_ID); 

	if(!devh) {
		fprintf(stderr, "Error finding USB device\n"); 
		goto out; 
	}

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

	unsigned char buf[65]; 
	int len; 

	while(1) {
		write_char('G');
		len = read_chars(buf, 64); 
		buf[len] = 0;
		fprintf(stdout, "Received: \"%s\"\n", buf); 
		sleep(1); 
	}

	libusb_release_interface(devh, 0); 

out:
	if(devh)
		libusb_close(devh); 
	libusb_exit(NULL);
	return rc; 
}

