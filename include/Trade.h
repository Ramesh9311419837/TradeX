#pragma once

class Trade {

private:
    long long buyOrderId;
    long long sellOrderId;
    int stockId;

    long long executionPricePaise;
    int quantity;

public:

    Trade(
        long long buyOrderId,
        long long sellOrderId,
        int stockId,
        long long executionPricePaise,
        int quantity
    );

    long long getBuyOrderId() const;
    long long getSellOrderId() const;

    int getStockId() const;

    long long getExecutionPricePaise() const;

    int getQuantity() const;

    void display() const;
};