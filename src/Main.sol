// SPDX-License-Identifier: MIT
pragma solidity ^0.8.0;

contract Main {
    
    mapping(address => uint256) balances;
    
    uint256 public baseFee = 0.000005 ether;

    constructor () {
        owner = msg.sender;
    }

    address a1;

    function deposit(uint256 _value) public payable {
        _value = msg.value;
        _total = _value + baseFee;

        require(_total <= balances[msg.sender], "Fondi Insufficienti!");
        balances[msg.sender] -= _total;
        address(this).balances += _total;
    }
}