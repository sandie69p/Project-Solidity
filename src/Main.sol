// SPDX-License-Identifier: MIT
pragma solidity ^0.8.0;

contract Main {
    address public owner;

    uint256 public numero = 10;

    constructor() {
        owner = msg.sender;
    }

    function set(uint256 _new) public {
        require(msg.sender == owner, "Non sei il capo!");
        numero = _new;
    }
}

