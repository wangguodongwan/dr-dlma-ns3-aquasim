/*
 * Copyright (c) 2016 University of Connecticut
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 */

#include "aqua-sim-routing-static.h"

#include "aqua-sim-address.h"
#include "aqua-sim-header-mac.h"
#include "aqua-sim-header-routing.h"
#include "aqua-sim-header-transport.h"
#include "aqua-sim-header.h"
#include "aqua-sim-pt-tag.h"
#include "aqua-sim-trailer.h"

#include "ns3/enum.h"
#include "ns3/log.h"
#include "ns3/string.h"

#include <fstream>
#include <sstream>
#include <utility>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("AquaSimStaticRouting");
NS_OBJECT_ENSURE_REGISTERED(AquaSimStaticRouting);

TypeId
AquaSimStaticRouting::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimStaticRouting")
            .SetParent<AquaSimRouting>()
            .AddConstructor<AquaSimStaticRouting>()
            .AddAttribute("RouteFile",
                          "Route file path.",
                          StringValue(""),
                          MakeStringAccessor(&AquaSimStaticRouting::SetRouteFile,
                                             &AquaSimStaticRouting::GetRouteFile),
                          MakeStringChecker())
            .AddAttribute("RouteTable",
                          "Static routes list. "
                          "In case a string is used to set this attribute, the string shall "
                          "contain route tuples separated by a semicolon (;) without spaces "
                          "before the opening brace of each tuple. "
                          "Each route tuple shall use the format {current, dst, nextHop}. "
                          "E.g., \"{1,3,2};{2,3,3}\" means packets at node 1 destined to node 3 "
                          "are forwarded to node 2, and packets at node 2 destined to node 3 "
                          "are forwarded to node 3. "
                          "An empty string indicates that no explicit routes are configured. "
                          "Equivalent C++ usage: "
                          "SetAttribute(\"RouteTable\", StringValue(\"{1,3,2};{2,3,3}\")) .",
                          StringValue(""),
                          MakeAttributeContainerAccessor<RouteTupleValue, ';', std::vector>(
                              &AquaSimStaticRouting::SetExplicitRouteTable,
                              &AquaSimStaticRouting::GetExplicitRouteTable),
                          MakeAttributeContainerChecker<RouteTupleValue, ';', std::vector>(
                              MakeTupleChecker<IntegerValue, IntegerValue, IntegerValue>(
                                  MakeIntegerChecker<int>(),
                                  MakeIntegerChecker<int>(),
                                  MakeIntegerChecker<int>())))
            .AddAttribute(
                "MissPolicy",
                "Action on route miss.",
                EnumValue(ROUTE_MISS_DROP),
                MakeEnumAccessor<AquaSimStaticRouting::RouteMissPolicy>(
                    &AquaSimStaticRouting::m_routeMissPolicy),
                MakeEnumChecker(ROUTE_MISS_DROP, "Drop", ROUTE_MISS_BROADCAST, "Broadcast"));
    return tid;
}

AquaSimStaticRouting::AquaSimStaticRouting()
    : m_routeMissPolicy(ROUTE_MISS_DROP)
{
}

AquaSimStaticRouting::AquaSimStaticRouting(const char* routeFile)
    : m_routeMissPolicy(ROUTE_MISS_DROP)
{
    NS_LOG_FUNCTION(this << routeFile);
    SetRouteFile(routeFile == nullptr ? "" : routeFile);
}

AquaSimStaticRouting::~AquaSimStaticRouting()
{
}

int64_t
AquaSimStaticRouting::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    return 0;
}

void
AquaSimStaticRouting::SetRouteTable(const char* routeFile)
{
    NS_LOG_FUNCTION(this << routeFile);
    SetRouteFile(routeFile == nullptr ? "" : routeFile);
}

void
AquaSimStaticRouting::AddRoutes(const RouteTable& routeEntries)
{
    NS_LOG_FUNCTION(this << routeEntries.size());

    if (routeEntries.empty())
    {
        NS_LOG_INFO("No routes added");
        return;
    }

    m_explicitRouteTable.insert(m_explicitRouteTable.end(),
                                routeEntries.begin(),
                                routeEntries.end());

    if (IsInitialized())
    {
        NS_LOG_INFO("Routes updated");
        ConfigureRouteTable();
    }
}

void
AquaSimStaticRouting::AddRoutes(std::initializer_list<RouteTuple> routeEntries)
{
    AddRoutes(RouteTable(routeEntries));
}

void
AquaSimStaticRouting::DoInitialize()
{
    NS_LOG_FUNCTION(this);
    ConfigureRouteTable();
    AquaSimRouting::DoInitialize();
}

void
AquaSimStaticRouting::SetRouteFile(std::string routeFile)
{
    NS_LOG_FUNCTION(this << routeFile);
    if (routeFile.empty())
    {
        return;
    }

    m_routeFilePath = std::move(routeFile);
    ReadRouteFile(m_routeFilePath);
    if (IsInitialized())
    {
        NS_LOG_INFO("Route file updated");
        ConfigureRouteTable();
    }
}

std::string
AquaSimStaticRouting::GetRouteFile() const
{
    return m_routeFilePath;
}

void
AquaSimStaticRouting::SetExplicitRouteTable(RouteTable routeEntries)
{
    NS_LOG_FUNCTION(this << routeEntries.size());

    m_explicitRouteTable = std::move(routeEntries);

    if (IsInitialized())
    {
        NS_LOG_INFO("Explicit route table updated");
        ConfigureRouteTable();
    }
}

AquaSimStaticRouting::RouteTable
AquaSimStaticRouting::GetExplicitRouteTable() const
{
    return m_explicitRouteTable;
}

void
AquaSimStaticRouting::ConfigureRouteTable()
{
    m_rTable.clear();
    if (!m_device)
    {
        NS_LOG_ERROR("No device connected to static routing");
        return;
    }
    const AquaSimAddress self = AquaSimAddress::ConvertFrom(m_device->GetAddress());

    NS_LOG_FUNCTION(this << self);

    for (const auto& route : m_fileRouteTable)
    {
        if (AquaSimAddress(std::get<0>(route)) == self)
        {
            AddActiveRoute(route, "file");
        }
    }

    for (const auto& route : m_explicitRouteTable)
    {
        if (AquaSimAddress(std::get<0>(route)) == self)
        {
            AddActiveRoute(route, "entry");
        }
    }

    NS_LOG_DEBUG("Routing " << AquaSimAddress::ConvertFrom(GetDevice()->GetAddress())
                            << " route count " << m_rTable.size());
}

void
AquaSimStaticRouting::ReadRouteFile(const std::string& routeFile)
{
    NS_LOG_FUNCTION(this << routeFile);
    NS_ASSERT(!routeFile.empty());

    m_fileRouteTable.clear();

    std::ifstream ifs(routeFile);
    if (!ifs.is_open())
    {
        NS_LOG_ERROR("Route file open fail " << routeFile);
        return;
    }

    NS_LOG_INFO("Load route file " << routeFile);

    std::string line;
    uint32_t lineNumber = 0;
    while (std::getline(ifs, line))
    {
        ++lineNumber;

        const std::string clean = CleanRouteText(line);
        if (clean.empty())
        {
            continue;
        }

        RouteTuple route;
        if (!ParseRouteTuple(clean, route))
        {
            NS_LOG_WARN("Bad route line " << lineNumber);
            continue;
        }

        m_fileRouteTable.push_back(route);
    }
}

std::string
AquaSimStaticRouting::CleanRouteText(const std::string& text) const
{
    std::string clean;
    clean.reserve(text.size());

    for (char ch : text)
    {
        // 注释符号，后面内容不处理
        if (ch == '#')
        {
            break;
        }
        // 逗号、制表符和回车都当作分隔符，统一替换为空格
        if (ch == ',' || ch == '\t' || ch == '\r')
        {
            clean.push_back(' ');
            continue;
        }

        clean.push_back(ch);
    }

    // 去掉首尾空格
    const auto begin = clean.find_first_not_of(' ');
    if (begin == std::string::npos)
    {
        return "";
    }
    const auto end = clean.find_last_not_of(' ');
    return clean.substr(begin, end - begin + 1);
}

bool
AquaSimStaticRouting::ParseRouteTuple(const std::string& text, RouteTuple& route) const
{
    std::istringstream istr(text);
    int currentNode = 0;
    int dstNode = 0;
    int nextHop = 0;
    std::string extra;

    if (!(istr >> currentNode >> dstNode >> nextHop))
    {
        return false;
    }

    if (istr >> extra)
    {
        return false;
    }

    route = RouteTuple{currentNode, dstNode, nextHop};
    return true;
}

void
AquaSimStaticRouting::AddActiveRoute(const RouteTuple& route, const char* source)
{
    const AquaSimAddress dst(std::get<1>(route));
    const AquaSimAddress nextHop(std::get<2>(route));
    auto it = m_rTable.find(dst);
    if (it != m_rTable.end())
    {
        if (it->second != nextHop)
        {
            NS_LOG_WARN("Route override " << source << " " << route);
        }
        else
        {
            NS_LOG_DEBUG("Routing " << AquaSimAddress::ConvertFrom(GetDevice()->GetAddress())
                                    << " same route " << source << " " << route);
        }
    }

    m_rTable[dst] = nextHop;
}

bool
AquaSimStaticRouting::LookupNextHop(const Ptr<Packet> p, AquaSimAddress& nextHop) const
{
    RoutingHeader rth;
    p->PeekHeader(rth);

    auto it = m_rTable.find(rth.GetDA());
    if (it == m_rTable.end())
    {
        return false;
    }

    nextHop = it->second;
    return true;
}

bool
AquaSimStaticRouting::TxProcess(Ptr<Packet> p, const Address& dest, uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this << p << dest << protocolNumber);

    RoutingHeader routingHeader;
    routingHeader.SetNumForwards((uint16_t)0);
    routingHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    routingHeader.SetDA(AquaSimAddress::ConvertFrom(dest));
    p->AddHeader(routingHeader);

    return Recv(p, dest, protocolNumber);
}

bool
AquaSimStaticRouting::Recv(Ptr<Packet> p, const Address& dest, uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this << p << dest << protocolNumber);
    // useless parameters for static routing now
    (void)dest;
    (void)protocolNumber;

    AquaSimTrailer ast;
    RoutingHeader rth;
    AquaSimAddress nextHop;
    p->RemoveTrailer(ast);

    if (AmIDst(p))
    {
        NS_LOG_INFO("Packet delivered");
        p->RemoveHeader(rth);
        p->AddTrailer(ast);
        return SendUp(p);
    }

    if (IsDeadLoop(p))
    {
        NS_LOG_WARN("Dead loop");
        return false;
    }

    if (!LookupNextHop(p, nextHop))
    {
        if (m_routeMissPolicy == ROUTE_MISS_BROADCAST)
        {
            nextHop = AquaSimAddress::GetBroadcast();
            NS_LOG_INFO("Routing " << AquaSimAddress::ConvertFrom(GetDevice()->GetAddress())
                                   << " miss and send broadcast");
        }
        else
        {
            NS_LOG_INFO("Routing " << AquaSimAddress::ConvertFrom(GetDevice()->GetAddress())
                                   << " miss and drop packet");
            return false;
        }
    }
    else
    {
        NS_LOG_INFO("Routing " << AquaSimAddress::ConvertFrom(GetDevice()->GetAddress())
                               << " next hop " << nextHop);
    }

    p->RemoveHeader(rth);
    rth.SetNumForwards(uint16_t(rth.GetNumForwards() + 1));
    p->AddHeader(rth);
    ast.SetNextHop(nextHop);
    p->AddTrailer(ast);

    return SendDown(p, nextHop);
}

std::ostream&
operator<<(std::ostream& os, AquaSimStaticRouting::RouteMissPolicy policy)
{
    switch (policy)
    {
    case AquaSimStaticRouting::ROUTE_MISS_DROP:
        os << "Drop";
        break;
    case AquaSimStaticRouting::ROUTE_MISS_BROADCAST:
        os << "Broadcast";
        break;
    default:
        os << "Unknown";
        break;
    }
    return os;
}

} // namespace ns3
