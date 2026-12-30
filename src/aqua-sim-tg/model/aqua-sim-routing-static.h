/*
 * Copyright (c) 2016 University of Connecticut
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 */

#ifndef AQUA_SIM_ROUTING_STATIC_H
#define AQUA_SIM_ROUTING_STATIC_H

#include "aqua-sim-address.h"
#include "aqua-sim-routing.h"

#include "ns3/attribute-container.h"
#include "ns3/integer.h"
#include "ns3/tuple.h"

#include <initializer_list>
#include <map>
#include <ostream>
#include <string>
#include <tuple>
#include <vector>

namespace ns3
{
/**
 * @ingroup aqua-sim
 *
 * @brief Static routing implementation.
 *
 * This class implements a static routing protocol using global route tuples
 * formatted as `(current, dest, next)`. Nodes extract their specific routes
 * from these global tuples to build local forwarding tables.
 *
 * Packet Processing:
 * - Upper Packets: Adds a static routing header before transmission.
 * - Receiving Packets: Delivers locally destined packets to upper layers.
 *   Forwards others by looking up the next hop, while preventing routing loops.
 * - Route Misses: Packets without a valid route are handled based on the
 *   configured `RouteMissPolicy` (e.g., dropped or broadcasted).
 *
 * Key Features:
 * - Load routes from external files (`RouteFile`) or attributes (`RouteTable`).
 * - Dynamically add or override routes via API (e.g., `AddRoutes()`).
 * - Rebuild routing tables at runtime.
 */
class AquaSimStaticRouting : public AquaSimRouting
{
  public:
    /**
     * @brief Route-miss action.
     */
    enum RouteMissPolicy
    {
        ROUTE_MISS_DROP,
        ROUTE_MISS_BROADCAST
    };

    using RouteTuple = std::tuple<int, int, int>;
    using RouteTable = std::vector<RouteTuple>;
    using RouteTupleValue = TupleValue<IntegerValue, IntegerValue, IntegerValue>;
    using RouteTableValue = AttributeContainerValue<RouteTupleValue, ';', std::vector>;

    /**
     * @brief Get the TypeId.
     * @return The object TypeId.
     */
    static TypeId GetTypeId();

    AquaSimStaticRouting();
    ~AquaSimStaticRouting() override;
    explicit AquaSimStaticRouting(const char* routeFile);

    // Delete copy constructor and assignment operator to avoid misuse
    AquaSimStaticRouting(const AquaSimStaticRouting&) = delete;
    AquaSimStaticRouting& operator=(const AquaSimStaticRouting&) = delete;

    // Inherited methods
    bool TxProcess(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) override;
    bool Recv(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) override;
    int64_t AssignStreams(int64_t stream) override;

    /**
     * @brief Replace the configured route file.
     * @param routeFile Route file path.
     */
    NS_DEPRECATED("Deprecated after aqua_v1.1: "
                  "Use TypeId::AddAttribute with the `RouteFile` attribute instead.")
    void SetRouteTable(const char* routeFile);
    /**
     * @brief Add explicit route entries.
     *
     * @param routeEntries Explicit route tuples.
     * Each item is `{current, dst, nextHop}`.
     */
    void AddRoutes(const RouteTable& routeEntries);
    /**
     * @brief Add explicit route entries.
     * @param routeEntries Explicit route tuples.
     * Example: `{{1, 3, 2}, {2, 3, 3}}`.
     */
    void AddRoutes(std::initializer_list<RouteTuple> routeEntries);

  protected:
    // Inherited methods
    void DoInitialize() override;

  private:
    /**
     * @brief Set the route file path and load file routes.
     * @param routeFile Route file path.
     */
    void SetRouteFile(std::string routeFile);
    /**
     * @brief Get the configured route file.
     * @return Route file path.
     */
    std::string GetRouteFile() const;
    /**
     * @brief Replace the explicit route table.
     * @param routeEntries Explicit route tuples.
     */
    void SetExplicitRouteTable(RouteTable routeEntries);
    /**
     * @brief Get the explicit route table (not including routes from file).
     * @return Explicit route tuples.
     */
    RouteTable GetExplicitRouteTable() const;
    /**
     * @brief Rebuild the active route table.
     */
    void ConfigureRouteTable();
    /**
     * @brief Read the configured route file into the file route table.
     * @param routeFile Route file path.
     */
    void ReadRouteFile(const std::string& routeFile);
    /**
     * @brief Clean one route string.
     * @param text Raw route string.
     * @return Clean route string.
     */
    std::string CleanRouteText(const std::string& text) const;
    /**
     * @brief Parse one cleaned route string.
     * @param text Clean route string.
     * @param route Parsed route tuple.
     * @return True if parsing succeeds.
     */
    bool ParseRouteTuple(const std::string& text, RouteTuple& route) const;
    /**
     * @brief Add one route to the active table.
     * @param route Route tuple for this node.
     * @param source Source label for logs.
     */
    void AddActiveRoute(const RouteTuple& route, const char* source);
    /**
     * @brief Look up the next hop for a packet.
     * @param p Packet to route.
     * @param nextHop Next hop on success.
     * @return True if a route exists.
     */
    bool LookupNextHop(const Ptr<Packet> p, AquaSimAddress& nextHop) const;

    std::string m_routeFilePath;
    RouteTable m_fileRouteTable;
    RouteTable m_explicitRouteTable;
    std::map<AquaSimAddress, AquaSimAddress> m_rTable;
    RouteMissPolicy m_routeMissPolicy;

}; // class AquaSimStaticRouting

std::ostream& operator<<(std::ostream& os, AquaSimStaticRouting::RouteMissPolicy policy);

} // namespace ns3

#endif /* AQUA_SIM_ROUTING_STATIC_H */
