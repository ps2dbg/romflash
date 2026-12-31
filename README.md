# romflash

romflash reimplementation, based on version 1.33

## Usage

### From dsnet
If you want to run romflash on a device system that does not have DRP installed or set up, set up [RDB](https://github.com/ps2dbg/RDB).  
Run the following on a host system in a terminal with [dsnet](https://github.com/ps2dbg/dsnet) installed, replacing `myps2` with the IP address of the device running the `dsnetm` instance.  
```bash
dsreset -d myps2 0 7 && dsistart -d myps2 host1:/path/to/romflash.irx -param1 -param2 /path/to/datafile.rom
```

### From ps2client
Make sure [ps2link](https://github.com/ps2dev/ps2link) is running on the target device.  
Run the following on a host system in a terminal with [ps2client](https://github.com/ps2dev/ps2client) installed, replacing `myps2` with the IP address of the device running the `ps2link` instance.  
```bash
ps2client -h myps2 reset && ps2client -h myps2 execiop host1:/path/to/romflash.irx -param1 -param2 /path/to/datafile.rom
```

Probe the DEV2 flash before writing a ROM image.

```bash
ps2client -h myps2 execiop host1:/path/to/romflash.irx -verbose -flash -probe
```

Write the ROM image after confirming that the probe found the expected flash device.

```bash
ps2client -h myps2 execiop host1:/path/to/romflash.irx -verbose -flash /path/to/datafile.rom
```

## Links

Relevant forum thread: https://bitbuilt.net/forums/index.php?threads/x.6503/  

## Implementation comparison

* Support for old kernels (pre-1.3.4 SDK) is missing.  

## License

MIT license; see `LICENSE` file for more information
