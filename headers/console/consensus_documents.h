#pragma once

// The documents of the network committee: without them a node takes no history past the Shadow activation, and
// nothing in the network hands them out. The build carries those of the network it dials
namespace ConsensusDocuments {

    // Runs in the data directory before the node starts. A profile with a trust anchor or a validator identity
    // keeps its documents: a validator holds its own, and an operator may have installed a later committee
    void installBundled();

} // namespace ConsensusDocuments
