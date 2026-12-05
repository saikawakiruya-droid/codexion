#include "internal.h"

bool	heap_push(t_heap *heap, t_request request)
{
	if (heap->size >= heap->capacity)
		return (false);
	heap->data[heap->size] = request;
	heap->size++;
	heap_sift_up(heap, heap->size - 1);
	return (true);
}

/*
** コーダー `id` の要求を、ヒープのどこにあっても削除する。最後の要素を
** その位置に移し、上下の両方向にヒープの性質を直す。
*/
void	heap_remove(t_heap *heap, int id)
{
	int	i;

	i = 0;
	while (i < heap->size && heap->data[i].id != id)
		i++;
	if (i >= heap->size)
		return ;
	heap->size--;
	if (i == heap->size)
		return ;
	heap->data[i] = heap->data[heap->size];
	heap_sift_down(heap, i);
	heap_sift_up(heap, i);
}
