/* No handset backlight or vibration device is exposed by this SDL port.
 * SPDX-License-Identifier: GPL-2.0-only */
package com.nokia.mid.ui;
public class DeviceControl {
    private DeviceControl() {}
    public static void startVibra(int frequency,long duration){if(frequency<0||frequency>100||duration<0)throw new IllegalArgumentException();}
    public static void stopVibra() {}
    public static void setLights(int num,int level){if(num!=0||level<0||level>100)throw new IllegalArgumentException();}
    public static void flashLights(long duration){if(duration<0)throw new IllegalArgumentException();}
}
