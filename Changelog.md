IntelMausi Changelog
====================
#### v1.0.9
- Moved the packet and descriptor logic to Rust (`MAUSI_RUST=NO` builds the C/C++ code)
- Fixed `start()` reporting success after a failure, and missing cleanup in this case
- Fixed DMA to freed buffers, a leaked interface and a leaked debugger packet pool when the driver is stopped
- Fixed a race between shutdown and interrupts, and a kernel panic in power state changes while the driver is not running
- Fixed interrupts being left masked until the next event after servicing an interrupt
- Fixed changes of medium and MTU enabling the hardware of a disabled interface
- Fixed the maximum MTU reported for chips without support for 9000 byte frames, and for IntelSnowMausi (no jumbo frames)
- Fixed the end of a dropped jumbo frame being delivered as a packet
- Fixed checksums reported as valid when the hardware has ignored them
- Fixed promiscuous mode being lost after a link change or chip reset
- Fixed shared, chained and stale packets being used by the kernel debugger
- Fixed a mbuf leak and a possible transmit stall in IntelSnowMausi
- Fixed forced WoL when WoL is disabled in the EEPROM, and Ultra Low Power mode being entered with WoL disabled or with wake on address match
- Fixed flow control settings of 10 MBit/s media, and the bit test used by the ICH8 link workaround
- Merged fixes from Linux e1000e:
    * Packet loss on Tiger Point and newer
    * Failure to load on Tiger Point with a missing NVM checksum (the NVM is read-only)
    * Slow ME firmware leaving the PHY in Ultra Low Power mode
    * Comparison of LTR latencies
    * Missed detection of ring tail pointers corrupted by ME firmware (82579)
    * PHY control register written back after a failed read
- I219-LM13 and newer now use their own device type, and I219-LM19/V19 are handled as Alder Point like in Linux

#### v1.0.8
- Minor fixes found by static analysis

#### v1.0.7
- Added force WOL support (`mausi-force-wol` device property or `-mausiwol` boot argument)

#### v1.0.6
- Fixed loading on 10.11 and earlier (regressed in 1.0.5)

#### v1.0.5
- Merged changes from 2.5.3d1
- Updated e1000e sources from Linux upstream branch
- Solved high-load throttling problem for I219 family
- Add support for new I219 Cannon-Point family devices
    * I219-LM13
    * I219-V13
    * I219-LM14
    * I219-V14
    * I219-LM15
    * I219-V15
    * I219-LM16
    * I219-V16
    * I219-LM17
    * I219-V17
    * I219-LM18
    * I219-V18
    * I219-LM19
    * I219-V19
- Fixed WoL on I219 family devices
- Use Random RSS key hash generation instead of static
- Fix IRQ mask for Cannon-Point devices
- Adjusted debug log

#### v1.0.4
- Added MacKernelSDK with Xcode 12 compatibility
- Added IntelSnowMausi variant for 10.6-10.8

#### v1.0.3
- Merged changes from 2.5.1d1

#### v1.0.2
- Merged changes from 2.5.0d14

#### v1.0.1
- Unified release archive names
- Fixed loading on 10.9

#### v1.0.0
- Initial release
