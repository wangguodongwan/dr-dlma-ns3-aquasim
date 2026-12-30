/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2024 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "aqua-sim-address.h"

#include "ns3/address.h"
#include "ns3/internet-module.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("AquaSimAddress");

uint8_t AquaSim8Address::m_nextAllocated = 0;

AquaSim8Address::AquaSim8Address(uint8_t addr)
    : m_address(addr)
{
}

void
AquaSim8Address::CopyFrom(const uint8_t* pBuffer)
{
    m_address = *pBuffer;
}

void
AquaSim8Address::CopyTo(uint8_t* pBuffer) const
{
    *pBuffer = m_address;
}

AquaSim8Address::
operator Address() const
{
    return ConvertTo();
}

AquaSim8Address
AquaSim8Address::ConvertFrom(const Address& address)
{
    NS_ASSERT(IsMatchingType(address));
    AquaSim8Address ret;
    address.CopyTo(&ret.m_address);
    return ret;
}

Address
AquaSim8Address::ConvertTo() const
{
    return Address(GetType(), &m_address, 1);
}

uint
AquaSim8Address::GetAsInt() const
{
    return static_cast<uint>(m_address);
}

bool
AquaSim8Address::IsMatchingType(const Address& address)
{
    return address.CheckCompatible(GetType(), 1);
}

AquaSim8Address
AquaSim8Address::Allocate()
{
    NS_LOG_FUNCTION_NOARGS();

    if (m_nextAllocated == 0)
    {
        Simulator::ScheduleDestroy(AquaSim8Address::ResetAllocationIndex);
    }

    m_nextAllocated++;
    NS_ASSERT_MSG(m_nextAllocated < 0xff, "AquaSimAddress space exhausted");

    return AquaSim8Address(m_nextAllocated);
}

void
AquaSim8Address::ResetAllocationIndex()
{
    NS_LOG_FUNCTION_NOARGS();
    m_nextAllocated = 0;
}

AquaSim8Address
AquaSim8Address::GetBroadcast()
{
    return AquaSim8Address(0xff);
}

AquaSim8Address
AquaSim8Address::IpToAquaAddress(Ipv4Address& ipAddr)
{
    uint32_t ip = ipAddr.Get();
    uint8_t lastnum = ((ip >> 0) & 0xff);
    return AquaSim8Address(lastnum);
}

Ipv4Address
AquaSim8Address::AquaAddressToIp(AquaSim8Address& aquaAddr)
{
    int id = aquaAddr.GetAsInt();
    std::string ip = "10.1.1." + std::to_string(id);
    return Ipv4Address(ip.c_str());
}

bool
AquaSim8Address::IsBroadcast() const
{
    return m_address == 0xff;
}

Address
AquaSim8Address::IntConvertTo(uint8_t addr)
{
    return Address(GetType(), &addr, 1);
}

uint8_t
AquaSim8Address::GetType()
{
    static uint8_t type = Address::Register();
    return type;
}

std::istream&
operator>>(std::istream& is, AquaSim8Address& address)
{
    NS_FATAL_ERROR("Not implemented yet.");
    // TODO: 需确定地址输入的格式需求再实现
    return is;
}

std::ostream&
operator<<(std::ostream& os, const AquaSim8Address& address)
{
    if (AquaSimAddressFormat::GetFormat() == AquaSimAddressFormat::HEX)
    {
        os << "0x" << std::hex << std::setw(2) << std::setfill('0') << address.GetAsInt()
           << std::dec;
    }
    else
    {
        os << address.GetAsInt();
    }
    return os;
}

// --------------------------------------------------

uint16_t AquaSim16Address::m_nextAllocated = 0;

AquaSim16Address::AquaSim16Address(uint16_t addr)
{
    m_address[0] = (addr >> 8) & 0xff;
    m_address[1] = (addr >> 0) & 0xff;
}

void
AquaSim16Address::CopyFrom(const uint8_t pBuffer[2])
{
    memcpy(m_address, pBuffer, 2);
}

void
AquaSim16Address::CopyTo(uint8_t pBuffer[2]) const
{
    memcpy(pBuffer, m_address, 2);
}

AquaSim16Address::
operator Address() const
{
    return ConvertTo();
}

AquaSim16Address
AquaSim16Address::ConvertFrom(const Address& address)
{
    NS_ASSERT(IsMatchingType(address));
    AquaSim16Address ret;
    address.CopyTo(ret.m_address);
    return ret;
}

Address
AquaSim16Address::ConvertTo() const
{
    return Address(GetType(), m_address, 2);
}

uint
AquaSim16Address::GetAsInt() const
{
    uint res = static_cast<uint>(m_address[0]);
    res <<= 8;
    res |= static_cast<uint>(m_address[1]);
    return res;
}

bool
AquaSim16Address::IsMatchingType(const Address& address)
{
    return address.CheckCompatible(GetType(), 2);
}

AquaSim16Address
AquaSim16Address::Allocate()
{
    NS_LOG_FUNCTION_NOARGS();

    if (m_nextAllocated == 0)
    {
        Simulator::ScheduleDestroy(AquaSim16Address::ResetAllocationIndex);
    }

    m_nextAllocated++;
    if ((m_nextAllocated & 0xff) == 0xff)
    {
        NS_ASSERT_MSG(m_nextAllocated < 0xffff, "AquaSimAddress space exhausted");
        m_nextAllocated++;
    }

    AquaSim16Address address;
    address.m_address[0] = (m_nextAllocated >> 8) & 0xff;
    address.m_address[1] = (m_nextAllocated >> 0) & 0xff;
    return address;
}

void
AquaSim16Address::ResetAllocationIndex()
{
    NS_LOG_FUNCTION_NOARGS();
    m_nextAllocated = 0;
}

AquaSim16Address
AquaSim16Address::GetBroadcast()
{
    return AquaSim16Address(0xffff);
}

AquaSim16Address
AquaSim16Address::IpToAquaAddress(Ipv4Address& ipAddr)
{
    NS_FATAL_ERROR("IpToAquaAddress() for 16 bit Not implemented!");
    return AquaSim16Address();
    // TODO: 该实现仅支持提取IP的最后8b，不符合16位地址设计初衷，暂取消
    // uint32_t ip = ipAddr.Get();
    // uint16_t lastnum = ((ip >> 0) & 0xff);
    // AquaSim16Address aquaAddr = AquaSim16Address(lastnum);
    // return aquaAddr;
}

Ipv4Address
AquaSim16Address::AquaAddressToIp(AquaSim16Address& aquaAddr)
{
    NS_FATAL_ERROR("AquaAddressToIp() for 16 bit Not implemented!");
    return Ipv4Address();
    // TODO: 该实现仅支持向10.1.1.x映射，不符合16位地址设计初衷，暂取消
    // int id = ConvertFrom(aquaAddr).GetAsInt();
    // std::string iptemp = "10.1.1." + std::to_string(id);
    // const char* ip = iptemp.c_str();
    // Ipv4Address ipAddr = Ipv4Address(ip);
    // return ipAddr;
}

bool
AquaSim16Address::IsBroadcast() const
{
    // TODO: 未确定16位地址广播地址的定义，暂沿用8位地址的判断方式
    if (m_address[0] == 0xff && m_address[1] == 0xff)
    {
        return true;
    }
    // 只有低8位为255，说明未使用类方法生成，虽视为广播地址，但给出警告
    if (m_address[1] == 0xff)
    {
        NS_LOG_WARN("AquaSim16Address: Address "
                    << *this
                    << " has only lower 8 bits as broadcast. Please replace AquaSimAddress(255) "
                       "with AquaSimAddress::GetBroadcast() to avoid confusion.");
        return true;
    }
    return false;
}

Address
AquaSim16Address::IntConvertTo(uint16_t addr)
{
    uint8_t other_address[2];
    other_address[0] = (addr >> 8) & 0xff;
    other_address[1] = (addr >> 0) & 0xff;
    return Address(GetType(), other_address, 2);
}

uint8_t
AquaSim16Address::GetType()
{
    static uint8_t type = Address::Register();
    return type;
}

std::ostream&
operator<<(std::ostream& os, const AquaSim16Address& address)
{
    if (AquaSimAddressFormat::GetFormat() == AquaSimAddressFormat::HEX)
    {
        os << "0x" << std::hex << std::setw(4) << std::setfill('0') << address.GetAsInt()
           << std::dec;
    }
    else
    {
        os << address.GetAsInt();
    }
    return os;
}

std::istream&
operator>>(std::istream& is, AquaSim16Address& address)
{
    NS_FATAL_ERROR("Not implemented yet.");
    // TODO: 需确定地址输入的格式需求再实现
    /*
    uint16_t x;
    is >> x;
    NS_ASSERT(0 <= x);
    address.m_address[0] = (x >> 8) & 0xff;
    address.m_address[1] = (x >> 0) & 0xff;
    return is;
    */

    /*std::string v;
    is >> v;

    std::string::size_type col = 0;
    for (uint8_t i = 0; i < 2; ++i)
      {
        std::string tmp;
        std::string::size_type next;
        next = v.find (":", col);
        if (next == std::string::npos)
          {
            tmp = v.substr (col, v.size ()-col);
            address.m_address[i] = strtoul (tmp.c_str(), 0);
            break;
          }
        else
          {
            tmp = v.substr (col, next-col);
            address.m_address[i] = strtoul (tmp.c_str(), 0);
            col = next + 1;
          }
      }
    */
    return is;
}

// -------------------------------------------

AquaSimAddressFormat::Format AquaSimAddressFormat::m_format = AquaSimAddressFormat::DEC;
bool AquaSimAddressFormat::m_formatLocked = false;

void
AquaSimAddressFormat::SetFormat(Format format)
{
    NS_ASSERT_MSG(!m_formatLocked, "Address format cannot be changed after first use");
    m_format = format;
}

AquaSimAddressFormat::Format
AquaSimAddressFormat::GetFormat()
{
    m_formatLocked = true; // Lock on first use
    return m_format;
}

/**
 * TODO: 地址分配自动管理功能。
 * 即可指定分配地址段，自动跳过已分配地址。可能对同时存在手动设置和自动分配地址的场景有用。
 * 该需求目前未知，实现方法未知。考虑到复杂性和实际需求，暂不实现。
 */
} // namespace ns3
