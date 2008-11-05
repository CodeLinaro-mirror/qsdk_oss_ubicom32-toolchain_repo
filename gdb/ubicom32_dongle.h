extern int dongle_interface_status (void);
extern int dongle_close (void);
extern int dongle_open (char *remote);
extern int dongle_read (char *pkt, unsigned int numbytes);
extern int dongle_write (char *packet, unsigned long length);
extern void dongle_error (const char *);
extern int dongle_poll(void);
