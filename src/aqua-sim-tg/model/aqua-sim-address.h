/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2024 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */
#ifndef AQUA_SIM_ADDRESS_H
#define AQUA_SIM_ADDRESS_H

#include "ns3/address.h"
#include "ns3/internet-module.h"

#include <cstring>
#include <iostream>

namespace ns3
{

class Address;
class AquaSim8Address;
class AquaSim16Address;

// using AquaSimAddress = AquaSim16Address;

using AquaSimAddress = AquaSim8Address;

/**
 * @ingroup aqua-sim
 *
 * @brief 8 bit addresses supported for aqua nodes and protocols. Inspired by UanAddress.
 */
class AquaSim8Address
{
  public:
    AquaSim8Address() = default;
    /**
     * @param addr The 8 bit unsigned integer used to create a AquaSim8Address object.
     *
     * Create a AquaSim8Address from an 8 bit unsigned integer.
     */
    AquaSim8Address(uint8_t addr);

    /**
     * @param pBuffer address in network order
     *
     * Copy the input address to our internal buffer.
     */
    void CopyFrom(const uint8_t* pBuffer);

    /**
     * @param pBuffer address in network order
     *
     * Copy the internal address to the input buffer.
     */
    void CopyTo(uint8_t* pBuffer) const;

    /**
     * @return The Address instance
     *
     * Convert to a generic Address.
     */
    operator Address() const;

    /**
     * @param address a generic Address to convert to AquaSimAddress
     * @return A new AquaSimAddress from address
     */
    static AquaSim8Address ConvertFrom(const Address& address);

    /**
     * @return The Address instance
     *
     * Convert this AquaSimAddress to a generic Address.
     */
    Address ConvertTo() const;

    /**
     * @return the unsigned integer of this address
     *
     * Convert an instance of this class to an unsigned integer.
     */
    uint GetAsInt() const;

    /**
     * @param address a generic Address
     * @return true if the address matches, false otherwise.
     *
     * Check that a generic Address is compatible with AquaSimAddress.
     */
    static bool IsMatchingType(const Address& address);

    /**
     * @return A newly allocated AquaSimAddress instance
     *
     * Allocate a new AquaSimAddress.
     */
    static AquaSim8Address Allocate();

    /**
     * Reset the allocation index to 0.
     *
     * This is automatically called if called
     * @code
     * Simulator::ScheduleDestroy();
     * @endcode
     * for clean up. It can also be called manually if needed.
     */
    static void ResetAllocationIndex();

    /**
     * @return The broadcast AquaSimAddress instance (0xFF)
     *
     * Get the broadcast address (0xFF) in small deployments.
     */
    static AquaSim8Address GetBroadcast();

    /**
     * @param ipAddr An Ipv4Address instance
     * @return The corresponding AquaSimAddress instance
     *
     * Convert Ipv4Address to AquaSimAddress. (internet layer to aqua layer)
     */
    static AquaSim8Address IpToAquaAddress(Ipv4Address& ipAddr);

    /**
     * @param aquaAddr An AquaSimAddress instance
     * @return The corresponding Ipv4Address instance
     *
     * Convert AquaSimAddress to Ipv4Address. (aqua layer to internet layer)
     */
    static Ipv4Address AquaAddressToIp(AquaSim8Address& aquaAddr);

    /**
     * @return true if the address is a broadcast address (0xFF)
     *
     * Checks if the address is a broadcast address (0xFF)
     */
    bool IsBroadcast() const;

    /**
     * A bad static function to convert uint8_t to Address.
     * AquaSim8Address should not provide this function.
     */
    NS_DEPRECATED("Deprecated after aqua_v1.1: "
                  "Avoid using it to implement protocol logic if possible.")
    static Address IntConvertTo(uint8_t addr);

  private:
    /**
     * @brief Return the Type of address.
     * @return type of address
     */
    static uint8_t GetType();

    friend bool operator<(const AquaSim8Address& a, const AquaSim8Address& b);
    friend bool operator==(const AquaSim8Address& a, const AquaSim8Address& b);
    friend bool operator!=(const AquaSim8Address& a, const AquaSim8Address& b);
    friend std::istream& operator>>(std::istream& is, AquaSim8Address& address);
    friend std::ostream& operator<<(std::ostream& os, const AquaSim8Address& address);

    static uint8_t m_nextAllocated; //!< Address allocation index
    uint8_t m_address{0};           //!< 8-bit address

}; // class AquaSim8Address

/**
 * Address comparison, less than.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a < b.
 */
inline bool
operator<(const AquaSim8Address& a, const AquaSim8Address& b)
{
    return a.m_address < b.m_address;
}

/**
 * Address comparison, equality.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a == b.
 */
inline bool
operator==(const AquaSim8Address& a, const AquaSim8Address& b)
{
    return a.m_address == b.m_address;
}

/**
 * Address comparison, unequal.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a != b.
 */
inline bool
operator!=(const AquaSim8Address& a, const AquaSim8Address& b)
{
    return !(a == b);
}

/**
 * Read \pname{address} from stream \pname{is} as 8 bit integer.
 *
 * @param is The input stream.
 * @param address The address variable to set.
 * @return The input stream.
 */
std::istream& operator>>(std::istream& is, AquaSim8Address& address);

/**
 * Write \pname{address} to stream \pname{os} as 8 bit integer.
 *
 * @param os The output stream.
 * @param address The address
 * @return The output stream.
 */
std::ostream& operator<<(std::ostream& os, const AquaSim8Address& address);

/**
 * @ingroup aqua-sim
 *
 * @brief 16 bit addresses supported for aqua nodes and protocols. Inspired by UanAddress.
 */
class AquaSim16Address
{
  public:
    AquaSim16Address() = default;
    /**
     * @param addr The 16 bit unsigned integer used to create a AquaSim16Address object.
     *
     * Create a AquaSim16Address from an 16 bit unsigned integer.
     */
    AquaSim16Address(uint16_t addr);

    /**
     * @param pBuffer address in network order
     *
     * Copy the input address to our internal buffer.
     */
    void CopyFrom(const uint8_t pBuffer[2]);

    /**
     * @param pBuffer address in network order
     *
     * Copy the internal address to the input buffer.
     */
    void CopyTo(uint8_t pBuffer[2]) const;

    /**
     * @return The Address instance
     *
     * Convert to a generic Address.
     */
    operator Address() const;

    /**
     * @param address a generic Address to convert to AquaSimAddress
     * @return A new AquaSimAddress from address
     */
    static AquaSim16Address ConvertFrom(const Address& address);

    /**
     * @return The Address instance
     *
     * Convert this AquaSimAddress to a generic Address.
     */
    Address ConvertTo() const;

    /**
     * @return the unsigned integer of this address
     *
     * Convert an instance of this class to a unsigned integer.
     */
    uint GetAsInt() const;

    /**
     * @param address a generic Address
     * @return true if the address matches, false otherwise.
     *
     * Check that a generic Address is compatible with AquaSimAddress.
     */
    static bool IsMatchingType(const Address& address);

    /**
     * @return A newly allocated AquaSimAddress instance
     *
     * Allocate a new AquaSimAddress.
     */
    static AquaSim16Address Allocate();

    /**
     * Reset the allocation index to 0.
     *
     * This is automatically called if called
     * @code
     * Simulator::ScheduleDestroy();
     * @endcode
     * for clean up. It can also be called manually if needed.
     */
    static void ResetAllocationIndex();

    /**
     * @return The broadcast AquaSimAddress instance (0x??FF)
     *
     * Get the broadcast address (0x??FF). The first 8 bit "??" used for subnetting in future (maybe
     * useless forever).
     */
    static AquaSim16Address GetBroadcast();

    /**
     * @param ipAddr An Ipv4Address instance
     * @return The corresponding AquaSimAddress instance
     *
     * Convert Ipv4Address to AquaSimAddress. (internet layer to aqua layer)
     */
    static AquaSim16Address IpToAquaAddress(Ipv4Address& ipAddr);

    /**
     * @param aquaAddr An AquaSimAddress instance
     * @return The corresponding Ipv4Address instance
     *
     * Convert AquaSimAddress to Ipv4Address. (aqua layer to internet layer)
     */
    static Ipv4Address AquaAddressToIp(AquaSim16Address& aquaAddr);

    /**
     * @return true if the address is a broadcast address (0x??FF)
     *
     * Checks if the address is a broadcast address (0x??FF)
     */
    bool IsBroadcast() const;

    /**
     * A bad static function to convert uint16_t to Address.
     * AquaSim16Address should not provide this function.
     */
    NS_DEPRECATED("Deprecated after aqua_v1.1: "
                  "Avoid using it to implement protocol logic if possible.")
    static Address IntConvertTo(uint16_t addr);

  private:
    /**
     * @brief Return the Type of address.
     * @return type of address
     */
    static uint8_t GetType();

    friend bool operator<(const AquaSim16Address& a, const AquaSim16Address& b);
    friend bool operator==(const AquaSim16Address& a, const AquaSim16Address& b);
    friend bool operator!=(const AquaSim16Address& a, const AquaSim16Address& b);
    friend std::istream& operator>>(std::istream& is, AquaSim16Address& address);
    friend std::ostream& operator<<(std::ostream& os, const AquaSim16Address& address);

    static uint16_t m_nextAllocated; //!< Address allocation index
    uint8_t m_address[2]{0};         //!< 16-bit address

}; // class AquaSim16Address

/**
 * Address comparison, less than.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a < b.
 */
inline bool
operator<(const AquaSim16Address& a, const AquaSim16Address& b)
{
    return memcmp(a.m_address, b.m_address, 2) < 0;
}

/**
 * Address comparison, equality.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a == b.
 */
inline bool
operator==(const AquaSim16Address& a, const AquaSim16Address& b)
{
    return memcmp(a.m_address, b.m_address, 2) == 0;
}

/**
 * Address comparison, unequal.
 *
 * @param a First address to compare.
 * @param b Second address to compare.
 * @return True if a != b.
 */
inline bool
operator!=(const AquaSim16Address& a, const AquaSim16Address& b)
{
    return memcmp(a.m_address, b.m_address, 2) != 0;
}

/**
 * @param is The input stream.
 * @param address The address variable to set.
 * @return The input stream.
 *
 * Read \pname{address} from stream \pname{is} as 16 bit integer.
 * Only supports decimal format.
 * @code
 * AquaSimAddress addr;
 * std::cin >> addr; // input "258" sets addr to 0x0102
 * @endcode
 */
std::istream& operator>>(std::istream& is, AquaSim16Address& address);

/**
 * Write \pname{address} to stream \pname{os} as 16 bit integer.
 *
 * @param os The output stream.
 * @param address The address
 * @return The output stream.
 */
std::ostream& operator<<(std::ostream& os, const AquaSim16Address& address);

/**
 * @brief AquaSimAddress output format configuration. Default is DECIMAL.
 *
 * This class provides static methods to set AquaSimAddress output format
 * to either decimal or hexadecimal. It can not be changed after first output.
 *
 * @code
 * int main(int argc, char *argv[])
 * {
 *     // Other code ...
 *     ns3::AquaSimAddressFormat::SetFormat(ns3::AquaSimAddressFormat::HEX);
 *     // Other code ...
 * }
 * @endcode
 */
class AquaSimAddressFormat
{
  public:
    enum Format
    {
        DEC, //!< Output as decimal integer (e.g., 258 or 15)
        HEX  //!< Output as hexadecimal (e.g., 0x0102 or 0x0F)
    };

    /**
     * @brief Set the output format for AquaSimAddress
     * @param format The format to use
     *
     * This must be called before any address output operations.
     * Cannot be changed after first use.
     */
    static void SetFormat(Format format);

    /**
     * @brief Get the current output format for AquaSimAddress
     * @return The current format
     */
    static Format GetFormat();

  private:
    static Format m_format;     //!< Current format
    static bool m_formatLocked; //!< Whether format is locked
};

} // namespace ns3

#endif /* AQUA_SIM_ADDRESS_H */
