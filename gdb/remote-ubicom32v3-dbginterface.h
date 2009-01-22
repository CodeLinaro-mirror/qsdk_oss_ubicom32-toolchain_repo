#ifdef __cplusplus
extern "C" {
#endif
extern int ubicom32v3currentThread;
extern int ubicom32v3_current_thread;
extern int ubicom32v3singleStep(unsigned int threadNo);
extern int ubicom32v3stopProcessor(void);
extern int ubicom32v3restartProcessor(unsigned int scratch3value);
extern int ubicom32v3writeRegisters( int threadNo, int regIndex, 
					 int *inBuf, unsigned int length);
extern int ubicom32v3readRegisters( int threadNo, int regIndex, int *dest, 
			  unsigned int length);
extern int ubicom32v3createTpacketMP(unsigned int threadNo);
extern int ubicom32v3createGpacket(unsigned char *buffer, unsigned int cpuType);
extern int ubicom32v3waitForBP(bpReason_t *reason);
extern int ubicom32v3waitForBPNoTrap(bpReason_t *reason);
extern int ubicom32v3writeMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3readMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3fastWriteMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3UltrafastWriteMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3fastReadMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3UltraFastReadMemory(unsigned int destAddr, unsigned int len, int *data);
extern int ubicom32v3UltraFastReadMemoryRaw(unsigned int destAddr, unsigned int len, int *data);
//extern int crcPgmMemory(unsigned int destAddr, unsigned int len, int *data);

extern int ubicom32v3isp_connect(char *remote);
extern int ubicom32v3isp_attach(void);
extern int ubicom32v3isp_close(void);
extern int ubicom32v3isp_reset(void);
extern int ubicom32v3gdbGetallRegs(int threadNo, ubicom32v3Regs_t *mainRegs);
extern int ubicom32v3isp_detach(void);
extern int ubicom32v3waitForBP(bpReason_t *reason);
extern int ubicom32v3singleStep(unsigned int threadNo);
extern int ubicom32v3cacheflushinvalidate(unsigned int startAddr, unsigned int length);
extern int ubicom32v3cacheinvalidate(unsigned int startAddr, unsigned int length);
extern int ubicom32v3setupDebuggerThread(unsigned int threadNo);
extern int ubicom32v3restoreDebuggerThread(unsigned int);
extern int ubicom32v3isp_bist(void);
extern int ubicom32v3isp_pll_init(void);
extern int ubicom32v3isp_download_fast_transfer_code(unsigned int address);
extern int ubicom32v3isp_force_run_cpu(unsigned int address);
extern int ubicom32v3isp_wakeup_downloader(void);
extern int ubicom32v3isp_make_thread0_alive(void);
extern int ubicom32v3hw_monitor_setup(unsigned int addr, unsigned int needEvent,
				unsigned int triggerEvent, unsigned int eventPattern, 
				unsigned int eventMask, unsigned int runCounter);
extern int ubicom32v3isp_hw_monitor_status(unsigned int *status, 
				     unsigned int *resBuf, unsigned int runCounter);
extern int ubicom32v3isp_initBackendToBootKernel( unsigned int downloader_len, int *downloader_data, unsigned long vma);

extern int ubicom32v3_write_flash_bytes (unsigned int address, char *buffer, int length);
extern int ubicom32v3_verify_bytes (unsigned int address, char *buffer, unsigned int length);
#ifdef __cplusplus
}
#endif
